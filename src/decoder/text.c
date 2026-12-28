#include "binary.h"
#include "decoder.h"
#include "dictionary.h"
#include "frequency.h"

static void
write_string(qwz_state_t *state, const char *s)
{
	while (*s) {
		qwz_write_byte(state, (uint8_t)*s++);
	}
}

static void
write_name(qwz_state_t *state, unsigned slot, int team)
{
	const char *name = state->names[slot];

	if (team) {
		qwz_write_byte(state, '(');
	}

	write_string(state, *name ? name : "unnamed");

	if (team) {
		write_string(state, "): ");
	}
}

static void
write_entry(qwz_state_t *state, unsigned row, const char *const *dictionary,
	unsigned index)
{
	/* The first chat and print slots refer to names from this game. */
	if (row == FREQUENCY_CHAT && index < 2 * MAX_CLIENTS) {
		write_name(state, index % MAX_CLIENTS, index < MAX_CLIENTS);
		return;
	}

	if (row == FREQUENCY_PRINT && index < MAX_CLIENTS) {
		write_name(state, index, 0);
		return;
	}

	write_string(state, dictionary[index]);
}

void
qwz_decode_string(decoder_t *d, unsigned row)
{
	const char *const *dictionary = qwz_dictionary(row);
	unsigned symbol;

	do {
		symbol = qwz_decode_symbol(d, row);

		if (symbol < SYMBOLS) {
			qwz_write_byte(&d->state, symbol);
		} else {
			write_entry(
				&d->state, row, dictionary, symbol - SYMBOLS);
		}
	} while (symbol);
}
