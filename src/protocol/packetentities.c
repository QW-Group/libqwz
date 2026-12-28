#include <string.h>

#include "binary.h"
#include "parser.h"

typedef struct {
	entity_t entities[ENTITIES];
	int present[ENTITIES];
} raw_entities_t;

static void
load_raw_base(raw_entities_t *raw, const entities_t *base)
{
	unsigned i;

	for (i = 0; i < base->count; i++) {
		unsigned number = base->list[i].number;

		raw->entities[number] = base->list[i];
		raw->present[number] = 1;
	}
}

static void
read_fields(qwz_state_t *state, entity_t *e, unsigned bits)
{
	int i;

	e->mask = bits & ENTITY_FIELD_MASK;

	if (bits & U_MODEL) {
		e->model = qwz_read_byte(state);
	}

	if (bits & U_FRAME) {
		e->frame = qwz_read_byte(state);
	}

	if (bits & U_COLORMAP) {
		e->color = qwz_read_byte(state);
	}

	if (bits & U_SKIN) {
		e->skin = qwz_read_byte(state);
	}

	if (bits & U_EFFECTS) {
		e->effects = qwz_read_byte(state);
	}

	for (i = 0; i < 3; i++) {
		if (bits & (U_ORIGIN1 << i)) {
			e->origin[i] = qwz_read_word(state);
		}

		if (bits & qwz_angle_bits[i]) {
			e->angle[i] = qwz_read_byte(state);
		}
	}
}

static void
read_raw_entity(qwz_state_t *state, raw_entities_t *raw, unsigned header)
{
	unsigned number = header & U_CHECKMOREBITS;
	unsigned bits = header & ~U_CHECKMOREBITS;
	entity_t *e = &raw->entities[number];

	if (bits & U_MOREBITS) {
		bits |= qwz_read_byte(state);
	}

	if (bits & U_REMOVE) {
		raw->present[number] = 0;
		return;
	}

	if (!raw->present[number]) {
		*e = state->baselines[number];
		e->number = number;
		raw->present[number] = 1;
	}

	read_fields(state, e, bits);
}

/* Raw QW deltas use an eight-bit sequence number, so their bases must
 * survive independently of the shorter QWZ prediction history. */
int
qwz_raw_entities(qwz_state_t *state, int delta)
{
	raw_entities_t raw;
	unsigned header;
	unsigned i;
	unsigned previous = MAX_CLIENTS;
	int ordered = 1;

	memset(raw.present, 0, sizeof(raw.present));

	if (delta) {
		unsigned ref = qwz_read_byte(state);

		if (!state->raw_valid[ref]) {
			state->history_after =
				(state->sequence & QW_SEQUENCE_MASK) +
				PACKET_HISTORY_SIZE;
		}

		load_raw_base(&raw, &state->raw_entities[ref]);
	}

	while ((header = qwz_read_word(state)) != 0) {
		unsigned number = header & U_CHECKMOREBITS;

		if (number <= previous || (header & U_REMOVE)) {
			ordered = 0;
		}

		previous = number;
		read_raw_entity(state, &raw, header);
	}

	state->packet.entities.count = 0;

	for (i = 0; i < ENTITIES; i++) {
		if (raw.present[i]) {
			qwz_append_entity(state, &raw.entities[i]);
		}
	}

	state->packet.has_entities = 1;

	return ordered;
}
