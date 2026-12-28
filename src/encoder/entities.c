#include "encoder.h"
#include "frequency.h"
#include "protocol/parser.h"
#include "qizmo.h"

typedef struct {
	uint8_t low;
	uint8_t high;
	uint8_t angle[3];
	uint16_t origin[3];
} entity_change_t;

static unsigned
field_mask(const entity_t *p, const entity_t *base)
{
	unsigned mask = 0;

	if (p->model != base->model) {
		mask |= PACKET_ENTITY_MODEL_FLAG;
	}

	if (p->frame != base->frame) {
		mask |= PACKET_ENTITY_FRAME_FLAG;
	}

	if (p->color != base->color) {
		mask |= PACKET_ENTITY_COLOR_MAP_FLAG;
	}

	if (p->skin != base->skin) {
		mask |= PACKET_ENTITY_SKIN_NUM_FLAG;
	}

	if (p->effects != base->effects) {
		mask |= PACKET_ENTITY_EFFECTS_FLAG;
	}

	return mask;
}

static void
plan_entity(
	entity_t *p, const entity_t *base, entity_change_t *change, int fresh)
{
	unsigned mask = field_mask(p, base);
	int i;

	for (i = 0; i < 3; i++) {
		uint8_t angle = p->angle[i] - base->angle[i];
		uint16_t origin = p->origin[i] - base->origin[i];

		change->angle[i] = angle - base->angle_delta[i];
		if (change->angle[i]) {
			mask |= PACKET_ENTITY_ANGLE1_FLAG << i;
		}

		change->origin[i] =
			qwz_pack_delta(origin - base->origin_delta[i]);
		mask |= qwz_delta_mask(change->origin[i]) << (8 + 2 * i);

		p->angle_delta[i] = fresh ? 0 : angle;
		p->origin_delta[i] = fresh ? 0 : origin;
	}

	/* The decoder starts a new entity's next update with an empty mask. */
	p->mask = fresh ? 0 : mask;

	change->low = (uint8_t)(mask ^ base->mask);
	change->high = (mask ^ base->mask) >> 8;

	if (change->low) {
		change->high |= PACKET_ENTITY_LOW_MASK_FLAG;
	}
}

static void
emit_fields(encoder_t *e, const entity_t *p, const entity_t *base,
	const entity_change_t *change)
{
	int i;

	if (change->high) {
		qwz_encode_symbol(e, FREQUENCY_MASK_HI, change->high);
	}

	if (change->low) {
		qwz_encode_symbol(e, FREQUENCY_MASK_LO, change->low);
	}

	if (p->model != base->model) {
		qwz_encode_symbol(e, FREQUENCY_ENTITY_MODEL,
			e->state.models.direct[p->model]);
	}

	if (p->frame != base->frame) {
		qwz_encode_symbol(e, FREQUENCY_ENTITY_FRAME,
			(uint8_t)(p->frame - base->frame));
	}

	if (p->color != base->color) {
		qwz_encode_symbol(e, FREQUENCY_ENTITY_COLOR,
			(uint8_t)(p->color - base->color));
	}

	if (p->skin != base->skin) {
		qwz_encode_symbol(e, FREQUENCY_ENTITY_SKIN,
			(uint8_t)(p->skin - base->skin));
	}

	if (p->effects != base->effects) {
		qwz_encode_symbol(e, FREQUENCY_ENTITY_EFFECTS,
			p->effects ^ base->effects);
	}

	for (i = 0; i < 3; i++) {
		if (change->angle[i]) {
			qwz_encode_symbol(e, FREQUENCY_ENTITY_ANGLE + i * 3,
				change->angle[i]);
		}
	}

	for (i = 0; i < 3; i++) {
		qwz_encode_delta(
			e, FREQUENCY_ENTITY_ORIGIN + i * 3, change->origin[i]);
	}
}

static void
insert_entity(encoder_t *e, entity_t *p, unsigned current)
{
	const entity_t *base = &e->state.baselines[p->number];
	entity_change_t change;
	unsigned difference = p->number - current;
	unsigned symbol;

	plan_entity(p, base, &change, 1);
	symbol = PACKET_ENTITY_NEW_FLAG;

	if (change.high) {
		symbol |= PACKET_ENTITY_PAYLOAD_FLAG;
	}

	if (difference < PACKET_ENTITY_NUMBER_EXTENSION_BASE) {
		qwz_encode_symbol(e, FREQUENCY_ENTITY, symbol | difference);
	} else {
		qwz_encode_symbol(e, FREQUENCY_ENTITY, symbol);
		difference -= PACKET_ENTITY_NUMBER_EXTENSION_BASE;

		while (difference >= PACKET_ENTITY_EXTENSION_CHUNK) {
			qwz_encode_symbol(e, FREQUENCY_NUMBER_EXT,
				PACKET_ENTITY_EXTENSION_CHUNK);
			difference -= PACKET_ENTITY_EXTENSION_CHUNK;
		}

		qwz_encode_symbol(e, FREQUENCY_NUMBER_EXT, difference);
	}

	emit_fields(e, p, base, &change);
}

static void
update_entity(encoder_t *e, entity_t *p, const entity_t *base, unsigned run)
{
	entity_change_t change;
	unsigned symbol;

	plan_entity(p, base, &change, 0);
	symbol = PACKET_ENTITY_PAYLOAD_FLAG;

	if (change.high) {
		symbol |= PACKET_ENTITY_HIGH_MASK_FLAG;
	}

	if (run < PACKET_ENTITY_RUN_EXTENSION_BASE) {
		qwz_encode_symbol(e, FREQUENCY_ENTITY, symbol | run);
	} else {
		qwz_encode_symbol(e, FREQUENCY_ENTITY, symbol);
		qwz_encode_symbol(e, FREQUENCY_ENTITY,
			run - PACKET_ENTITY_RUN_EXTENSION_BASE);
	}

	emit_fields(e, p, base, &change);
}

void
qwz_encode_packet_entities(encoder_t *e)
{
	packet_t *packet = &e->state.packet;
	const entities_t *base = packet->base ? &packet->base->entities : NULL;
	const entity_t *old = base ? base->list : NULL;
	unsigned remaining = base ? base->count : 0;
	entity_t *p = packet->entities.list;
	unsigned current = MAX_CLIENTS;
	unsigned run = 1;
	unsigned count;

	qwz_raw_entities(&e->state, 0);
	count = packet->entities.count;

	while (remaining || count) {
		if (!remaining || (count && p->number < old->number)) {
			insert_entity(e, p, current);
			current = p++->number;
			count--;
		} else if (!count || old->number < p->number) {
			qwz_encode_symbol(e, FREQUENCY_ENTITY, run);
			current = old++->number;
			remaining--;
		} else if (!qwz_entity_flags(p, old)) {
			*p++ = *old++;
			remaining--;
			count--;
			run++;
			continue;
		} else {
			update_entity(e, p, old, run);
			current = p++->number;
			old++;
			remaining--;
			count--;
		}

		run = 1;
	}

	qwz_encode_symbol(e, FREQUENCY_ENTITY, 0);
}
