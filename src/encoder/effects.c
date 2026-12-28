#include <string.h>

#include "binary.h"
#include "encoder.h"
#include "frequency.h"
#include "operations.h"
#include "qizmo.h"

static void
encode_coordinates(encoder_t *e, unsigned row, const uint16_t pos[3],
	const uint16_t base[3])
{
	int i;

	for (i = 0; i < 3; i++) {
		qwz_encode_pair(
			e, row + 2 * i, qwz_pack_delta(pos[i] - base[i]));
	}
}

static const uint16_t *
reference(
	const qwz_state_t *s, const uint16_t pos[3], int sound, unsigned *flags)
{
	const packet_t *p = &s->packet;
	const uint16_t *base;

	if (!memcmp(pos, p->last_origin, sizeof(p->last_origin))) {
		*flags |= COORDINATE_LAST_REFERENCE;
		return p->last_origin;
	}

	if (sound && p->last_entity <= MAX_CLIENTS) {
		base = qwz_effect_reference(
			s, SOUND_BASE_PLAYER_REFERENCE, sound);

		if (base && !memcmp(pos, base, sizeof(p->last_origin))) {
			*flags |= SOUND_BASE_PLAYER_REFERENCE;
			return base;
		}
	}

	base = qwz_effect_reference(s, 0, sound);
	return base ? base : p->last_origin;
}

static void
effect_origin(encoder_t *e, int sound, uint16_t entity_delta)
{
	packet_t *p = &e->state.packet;
	unsigned flags = entity_delta ? BEAM_ENTITY_DELTA : 0;
	uint16_t pos[3];
	uint16_t delta[3];
	const uint16_t *base;
	int i;

	qwz_read_vector(&e->state, pos);
	base = reference(&e->state, pos, sound, &flags);

	for (i = 0; i < 3; i++) {
		delta[i] = qwz_pack_delta(pos[i] - base[i]);
		flags |= qwz_delta_mask(delta[i]) << (2 * i);
	}

	qwz_encode_symbol(
		e, sound ? FREQUENCY_SOUND_FLAGS : FREQUENCY_BEAM_FLAGS, flags);

	if (entity_delta) {
		qwz_encode_pair(e, FREQUENCY_BEAM, entity_delta);
	}

	for (i = 0; i < 3; i++) {
		qwz_encode_delta(e, FREQUENCY_COORD + 2 * i, delta[i]);
	}

	memcpy(p->last_origin, pos, sizeof(pos));
}

static void
sound_effect(encoder_t *e)
{
	qwz_state_t *s = &e->state;
	uint16_t channel = qwz_read_word(s);

	qwz_encode_pair(e, FREQUENCY_CHANNEL,
		channel ^ (s->packet.last_entity << SOUND_ENTITY_SHIFT));
	s->packet.last_entity =
		(channel >> SOUND_ENTITY_SHIFT) & SOUND_ENTITY_MASK;

	if (channel & SND_VOLUME) {
		qwz_encode_symbol(e, FREQUENCY_VOLUME, qwz_read_byte(s));
	}

	if (channel & SND_ATTENUATION) {
		qwz_encode_symbol(e, FREQUENCY_ATTENUATION, qwz_read_byte(s));
	}

	qwz_encode_symbol(
		e, FREQUENCY_SOUND, s->sounds.direct[qwz_read_byte(s)]);
	effect_origin(e, 1, 0);
}

static void
beam(encoder_t *e)
{
	packet_t *p = &e->state.packet;
	uint16_t previous = p->last_entity;

	p->last_entity = qwz_read_word(&e->state);
	effect_origin(e, 0, previous ^ p->last_entity);
}

static void
temp_entity(encoder_t *e)
{
	qwz_state_t *s = &e->state;
	packet_t *p = &s->packet;
	unsigned type = qwz_read_byte(s);
	uint16_t pos[3];

	qwz_encode_symbol(e, FREQUENCY_TEMP, type);

	if (qwz_has_count(type)) {
		qwz_encode_symbol(e, FREQUENCY_COUNT, qwz_read_byte(s));
	} else if (qwz_is_beam(type)) {
		beam(e);
	}

	qwz_read_vector(s, pos);
	encode_coordinates(e, FREQUENCY_TEMP_COORD, pos, p->last_origin);
	memcpy(p->last_origin, pos, sizeof(pos));
}

static void
damage(encoder_t *e)
{
	qwz_state_t *s = &e->state;
	uint16_t pos[3];

	qwz_encode_symbol(e, FREQUENCY_ARMOR, qwz_read_byte(s));
	qwz_encode_symbol(e, FREQUENCY_BLOOD, qwz_read_byte(s));
	qwz_read_vector(s, pos);

	if (!pos[0] && !pos[1] && !pos[2]) {
		qwz_encode_symbol(e, FREQUENCY_DAMAGE_FROM, 0);
		return;
	}

	qwz_encode_symbol(e, FREQUENCY_DAMAGE_FROM, 1);
	encode_coordinates(e, FREQUENCY_DAMAGE_COORD, pos,
		s->packet.players.list[0].origin);
}

static void
nails(encoder_t *e)
{
	unsigned count = qwz_read_byte(&e->state);
	uint8_t projectile[NAIL_PROJECTILE_SIZE];
	unsigned i;
	unsigned j;

	qwz_encode_symbol(e, FREQUENCY_NAILS, count);
	qwz_nail_base(projectile, e->state.packet.players.list[0].origin);

	for (i = 0; i < count; i++) {
		for (j = 0; j < sizeof(projectile); j++) {
			uint8_t value = qwz_read_byte(&e->state);

			qwz_encode_symbol(e, FREQUENCY_NAIL + j,
				(uint8_t)(value - projectile[j]));
			projectile[j] = value;
		}
	}
}

void
qwz_encode_effect(encoder_t *e, unsigned op)
{
	packet_t *p = &e->state.packet;
	uint16_t entity;

	switch (op) {
	case SVC_SOUND:
		sound_effect(e);
		break;

	case SVC_TEMP_ENTITY:
		temp_entity(e);
		break;

	case SVC_DAMAGE:
		damage(e);
		break;

	case SVC_NAILS:
		nails(e);
		break;

	case SVC_MUZZLEFLASH:
		entity = qwz_read_word(&e->state);
		qwz_encode_pair(e, FREQUENCY_BEAM, entity ^ p->last_entity);
		p->last_entity = entity;
		break;
	}
}
