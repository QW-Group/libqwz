#include <math.h>
#include <string.h>

#include "dictionary.h"
#include "encoder.h"
#include "frequency.h"

/* Some decoder expansions have no entry in Qizmo's search tables. */
#define PRINT_DICTIONARY_START        (SYMBOLS + MAX_CLIENTS)
#define CHAT_DICTIONARY_START         (SYMBOLS + 2 * MAX_CLIENTS)

#define CENTER_PRINT_DICTIONARY_LIMIT 0x125
#define CHAT_DICTIONARY_LIMIT         0x1fe
#define STUFF_TEXT_DICTIONARY_LIMIT   0x19a

typedef struct {
	const char *expansion;
	size_t length;
	unsigned symbol;
} dictionary_entry_t;

typedef struct {
	const char *const *expansions;
	const uint32_t *cumulative;
	unsigned first_symbol;
} dictionary_t;

static unsigned
insertion_point(const dictionary_entry_t *entries, unsigned count,
	const char *expansion)
{
	unsigned low = 0;
	unsigned high = count;

	while (low < high) {
		unsigned middle = (low + high) / 2;
		int comparison = strcmp(entries[middle].expansion, expansion);

		if (!comparison) {
			return middle;
		}

		if (comparison < 0) {
			low = middle + 1;
		} else {
			high = middle;
		}
	}

	return low;
}

static unsigned
build_qizmo_dictionary(dictionary_entry_t *entries, unsigned row,
	const char *const *dictionary)
{
	unsigned first_symbol = SYMBOLS;
	unsigned symbol_limit = STUFF_TEXT_DICTIONARY_LIMIT;
	unsigned count = 0;
	unsigned symbol;

	if (row == FREQUENCY_CHAT) {
		first_symbol = CHAT_DICTIONARY_START;
		symbol_limit = CHAT_DICTIONARY_LIMIT;
	} else if (row == FREQUENCY_CENTER) {
		symbol_limit = CENTER_PRINT_DICTIONARY_LIMIT;
	}

	for (symbol = first_symbol; symbol < symbol_limit; symbol++) {
		const char *expansion = dictionary[symbol - SYMBOLS];
		unsigned at;

		if (!*expansion) {
			continue;
		}

		at = insertion_point(entries, count, expansion);
		memmove(entries + at + 1, entries + at,
			(count - at) * sizeof(*entries));

		entries[at].expansion = expansion;
		entries[at].length = strlen(expansion);
		entries[at].symbol = symbol;
		count++;
	}

	return count;
}

/* Searching past the current interval can select a longer prefix
 * than Qizmo would have found. */
static const dictionary_entry_t *
longest_prefix(const dictionary_entry_t *best, const dictionary_entry_t *end,
	const char *input)
{
	const dictionary_entry_t *candidate;

	for (candidate = best + 1; candidate < end; candidate++) {
		if (candidate->length <= best->length ||
			strncmp(candidate->expansion, input,
				candidate->length)) {
			break;
		}

		best = candidate;
	}

	return best;
}

static const dictionary_entry_t *
qizmo_dictionary_lookup(
	const dictionary_entry_t *entries, unsigned count, const char *input)
{
	unsigned low = 0;
	unsigned high = count;

	while (low < high) {
		unsigned middle = (low + high) / 2;
		const dictionary_entry_t *entry = entries + middle;
		int comparison =
			strncmp(entry->expansion, input, entry->length);

		if (comparison < 0) {
			low = middle + 1;
			continue;
		}

		if (comparison > 0) {
			high = middle;
			continue;
		}

		return longest_prefix(entry, entries + high, input);
	}

	return NULL;
}

static void
encode_prefixes(encoder_t *e, unsigned row, const char *data,
	const char *const *dictionary)
{
	dictionary_entry_t entries[SYMBOLS];
	unsigned count = build_qizmo_dictionary(entries, row, dictionary);

	while (*data) {
		const dictionary_entry_t *entry =
			qizmo_dictionary_lookup(entries, count, data);

		if (entry) {
			qwz_encode_symbol(e, row, entry->symbol);
			data += entry->length;
		} else {
			qwz_encode_symbol(e, row, (uint8_t)*data++);
		}

		/* Centerprints permit just one substitution at the start. */
		if (row == FREQUENCY_CENTER) {
			break;
		}
	}

	qwz_encode_bytes(e, row, (const uint8_t *)data, strlen(data) + 1);
}

static double
paired_symbol_cost(const uint32_t *cumulative, unsigned symbol)
{
	uint32_t lower = symbol ? cumulative[symbol - 1] : 0;
	uint32_t width = cumulative[symbol] - lower;

	return width ? 32.0 - log((double)width) / log(2.0) : HUGE_VAL;
}

static void
choose_symbol(text_t *plan, const dictionary_t *dictionary, const char *data,
	size_t offset)
{
	const uint32_t *cumulative = dictionary->cumulative;
	unsigned literal = (uint8_t)data[offset];
	unsigned symbol;

	plan->choice[offset] = literal;
	plan->cost[offset] = paired_symbol_cost(cumulative, literal) +
		plan->cost[offset + 1];

	for (symbol = dictionary->first_symbol; symbol < PAIRED_SYMBOLS;
		symbol++) {
		const char *expansion =
			dictionary->expansions[symbol - SYMBOLS];
		double candidate_cost;
		size_t length;

		if (*expansion != data[offset]) {
			continue;
		}

		length = strlen(expansion);
		if (strncmp(data + offset, expansion, length)) {
			continue;
		}

		candidate_cost = paired_symbol_cost(cumulative, symbol) +
			plan->cost[offset + length];

		/* A tie must preserve Qizmo's literal or earlier dictionary
		 * entry. */
		if (candidate_cost < plan->cost[offset]) {
			plan->cost[offset] = candidate_cost;
			plan->choice[offset] = symbol;
		}
	}
}

/* Work backwards so the cost of each possible suffix is already known. */
static void
plan_optimal_dictionary_string(text_t *plan, unsigned row, const char *data,
	const char *const *expansions)
{
	dictionary_t dictionary;
	size_t offset = strlen(data);

	dictionary.expansions = expansions;
	dictionary.cumulative = qwz_model(row).cumulative;
	dictionary.first_symbol =
		row == FREQUENCY_PRINT ? PRINT_DICTIONARY_START : SYMBOLS;

	plan->cost[offset] = paired_symbol_cost(dictionary.cumulative, 0);

	while (offset) {
		offset--;
		choose_symbol(plan, &dictionary, data, offset);
	}
}

void
qwz_encode_string(encoder_t *e, unsigned row, const char *data)
{
	const char *const *dictionary = qwz_dictionary(row);
	size_t offset = 0;

	if (!dictionary) {
		qwz_encode_bytes(
			e, row, (const uint8_t *)data, strlen(data) + 1);
		return;
	}

	if (row == FREQUENCY_CENTER || row == FREQUENCY_CHAT ||
		row == FREQUENCY_STUFF) {
		encode_prefixes(e, row, data, dictionary);
		return;
	}

	plan_optimal_dictionary_string(&e->strings, row, data, dictionary);

	while (data[offset]) {
		unsigned symbol = e->strings.choice[offset];

		qwz_encode_symbol(e, row, symbol);
		offset += symbol < SYMBOLS
			? 1
			: strlen(dictionary[symbol - SYMBOLS]);
	}

	qwz_encode_symbol(e, row, 0);
}
