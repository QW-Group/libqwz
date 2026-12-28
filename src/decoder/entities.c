#include "binary.h"
#include "decoder.h"
#include "frequency.h"
#include "qizmo.h"

typedef struct {
	const entity_t *next;
	unsigned remaining;
	unsigned number;
} entity_cursor_t;

static void
write_entity(qwz_state_t *state, const entity_t *e)
{
	unsigned bits = qwz_entity_flags(e, &state->baselines[e->number]);
	int i;

	qwz_write_word(state, e->number | (bits & ~U_CHECKMOREBITS));

	if (bits & U_MOREBITS) {
		qwz_write_byte(state, bits);
	}

	if (bits & U_MODEL) {
		qwz_write_byte(state, e->model);
	}

	if (bits & U_FRAME) {
		qwz_write_byte(state, e->frame);
	}

	if (bits & U_COLORMAP) {
		qwz_write_byte(state, e->color);
	}

	if (bits & U_SKIN) {
		qwz_write_byte(state, e->skin);
	}

	if (bits & U_EFFECTS) {
		qwz_write_byte(state, e->effects);
	}

	for (i = 0; i < 3; i++) {
		if (bits & (U_ORIGIN1 << i)) {
			qwz_write_word(state, e->origin[i]);
		}

		if (bits & qwz_angle_bits[i]) {
			qwz_write_byte(state, e->angle[i]);
		}
	}
}

static void
update_fields(decoder_t *d, entity_t *e, unsigned mask)
{
	if (mask & PACKET_ENTITY_MODEL_FLAG) {
		e->model = d->state.models.remap[qwz_decode_symbol(
			d, FREQUENCY_ENTITY_MODEL)];
	}

	if (mask & PACKET_ENTITY_FRAME_FLAG) {
		e->frame += qwz_decode_symbol(d, FREQUENCY_ENTITY_FRAME);
	}

	if (mask & PACKET_ENTITY_COLOR_MAP_FLAG) {
		e->color += qwz_decode_symbol(d, FREQUENCY_ENTITY_COLOR);
	}

	if (mask & PACKET_ENTITY_SKIN_NUM_FLAG) {
		e->skin += qwz_decode_symbol(d, FREQUENCY_ENTITY_SKIN);
	}

	if (mask & PACKET_ENTITY_EFFECTS_FLAG) {
		e->effects ^= qwz_decode_symbol(d, FREQUENCY_ENTITY_EFFECTS);
	}
}

/* New entities have no motion history. Their first deltas are relative
 * to the spawn baseline, so only later updates accumulate velocity. */
static void
update_motion(decoder_t *d, entity_t *e, unsigned mask, int fresh)
{
	int i;

	for (i = 0; i < 3; i++) {
		unsigned delta = 0;

		if (mask & (PACKET_ENTITY_ANGLE1_FLAG << i)) {
			delta = qwz_decode_symbol(
				d, FREQUENCY_ENTITY_ANGLE + i * 3);
		}

		if (!fresh) {
			e->angle_delta[i] += delta;
			delta = e->angle_delta[i];
		}

		e->angle[i] += delta;
	}

	for (i = 0; i < 3; i++) {
		uint16_t delta = qwz_decode_delta(d,
			FREQUENCY_ENTITY_ORIGIN + i * 3, mask >> (8 + 2 * i));

		if (!fresh) {
			e->origin_delta[i] += delta;
			delta = e->origin_delta[i];
		}

		e->origin[i] += delta;
	}
}

static void
update_entity(decoder_t *d, entity_t *e, int fresh, int high)
{
	unsigned mask = e->mask;

	if (high) {
		mask ^= qwz_decode_symbol(d, FREQUENCY_MASK_HI) << 8;
	}

	if (mask & (PACKET_ENTITY_LOW_MASK_FLAG << 8)) {
		mask ^= qwz_decode_symbol(d, FREQUENCY_MASK_LO);
	}

	update_fields(d, e, mask);
	update_motion(d, e, mask, fresh);
	e->mask = fresh ? 0 : mask & ENTITY_FIELD_MASK;
}

static unsigned
next_number(decoder_t *d, unsigned current, unsigned symbol)
{
	unsigned delta = symbol & PACKET_ENTITY_NUMBER_DELTA_MASK;

	if (!delta) {
		unsigned ext;

		delta = PACKET_ENTITY_NUMBER_EXTENSION_BASE;
		do {
			ext = qwz_decode_symbol(d, FREQUENCY_NUMBER_EXT);
			delta += ext;
		} while (ext == PACKET_ENTITY_EXTENSION_CHUNK &&
			delta < ENTITIES);
	}

	if (current + delta >= ENTITIES) {
		qwz_fail(&d->state.codec, QWZ_ERR_ENTITY_INDEX);
	}

	return current + delta;
}

static void
copy_next(decoder_t *d, entity_cursor_t *cursor)
{
	qwz_append_entity(&d->state, cursor->next++);
	cursor->remaining--;
}

static void
insert_entity(decoder_t *d, entity_cursor_t *cursor, unsigned symbol)
{
	unsigned number = next_number(d, cursor->number, symbol);
	entity_t *e;

	while (cursor->remaining && cursor->next->number < number) {
		copy_next(d, cursor);
	}

	if (cursor->remaining && cursor->next->number == number) {
		qwz_fail(&d->state.codec, QWZ_ERR_DUPLICATE_ENTITY);
	}

	cursor->number = number;
	e = qwz_append_entity(&d->state, &d->state.baselines[number]);
	e->number = number;

	if (symbol & PACKET_ENTITY_PAYLOAD_FLAG) {
		update_entity(d, e, 1, 1);
	}
}

/* The run includes the entity being changed or removed. */
static int
apply_run(decoder_t *d, entity_cursor_t *cursor, unsigned symbol)
{
	int update = (symbol & PACKET_ENTITY_PAYLOAD_FLAG) != 0;
	unsigned run = update ? symbol & PACKET_ENTITY_RUN_MASK : symbol;

	if (!run) {
		run = PACKET_ENTITY_RUN_EXTENSION_BASE +
			qwz_decode_symbol(d, FREQUENCY_ENTITY);
	}

	if (run > cursor->remaining) {
		return 0;
	}

	while (run-- > 1) {
		copy_next(d, cursor);
	}

	cursor->number = cursor->next->number;

	if (update) {
		entity_t *e = qwz_append_entity(&d->state, cursor->next);

		update_entity(
			d, e, 0, (symbol & PACKET_ENTITY_HIGH_MASK_FLAG) != 0);
	}

	cursor->next++;
	cursor->remaining--;

	return 1;
}

int
qwz_decode_packet_entities(decoder_t *d)
{
	packet_t *p = &d->state.packet;
	entity_cursor_t cursor = {NULL, 0, MAX_CLIENTS};
	unsigned i;
	unsigned symbol;

	if (p->base) {
		cursor.next = p->base->entities.list;
		cursor.remaining = p->base->entities.count;
	}

	p->entities.count = 0;

	while ((symbol = qwz_decode_symbol(d, FREQUENCY_ENTITY)) != 0) {
		if (symbol & PACKET_ENTITY_NEW_FLAG) {
			insert_entity(d, &cursor, symbol);
		} else if (!apply_run(d, &cursor, symbol)) {
			return 0;
		}
	}

	while (cursor.remaining) {
		copy_next(d, &cursor);
	}

	p->has_entities = 1;

	for (i = 0; i < p->entities.count; i++) {
		write_entity(&d->state, &p->entities.list[i]);
	}

	qwz_write_word(&d->state, 0);

	return 1;
}
