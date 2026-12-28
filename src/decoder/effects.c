#include <string.h>

#include "binary.h"
#include "decoder.h"
#include "frequency.h"
#include "operations.h"
#include "qizmo.h"

#define COORDINATE_DELTA_MASK 0x3f

static void
decode_coordinates(
	decoder_t *d, unsigned row, uint16_t origin[3], unsigned mask)
{
	int i;

	for (i = 0; i < 3; i++) {
		origin[i] += qwz_decode_delta(d, row + 2 * i, mask >> (2 * i));
	}

	qwz_write_vector(&d->state, origin);
}

static void
effect_origin(decoder_t *d, unsigned flags, int sound)
{
	packet_t *p = &d->state.packet;
	const uint16_t *origin = qwz_effect_reference(&d->state, flags, sound);

	if (origin) {
		memcpy(p->last_origin, origin, sizeof(p->last_origin));
	}

	decode_coordinates(d, FREQUENCY_COORD, p->last_origin, flags);
}

static void
sound_effect(decoder_t *d)
{
	packet_t *p = &d->state.packet;
	uint16_t channel = (p->last_entity << SOUND_ENTITY_SHIFT) ^
		qwz_decode_pair(d, FREQUENCY_CHANNEL);

	p->last_entity = (channel >> SOUND_ENTITY_SHIFT) & SOUND_ENTITY_MASK;
	qwz_write_word(&d->state, channel);

	if (channel & SND_VOLUME) {
		qwz_write_byte(
			&d->state, qwz_decode_symbol(d, FREQUENCY_VOLUME));
	}

	if (channel & SND_ATTENUATION) {
		qwz_write_byte(
			&d->state, qwz_decode_symbol(d, FREQUENCY_ATTENUATION));
	}

	qwz_write_byte(&d->state,
		d->state.sounds.remap[qwz_decode_symbol(d, FREQUENCY_SOUND)]);
	effect_origin(d, qwz_decode_symbol(d, FREQUENCY_SOUND_FLAGS), 1);
}

static void
beam(decoder_t *d)
{
	unsigned flags = qwz_decode_symbol(d, FREQUENCY_BEAM_FLAGS);

	if (flags & BEAM_ENTITY_DELTA) {
		d->state.packet.last_entity ^=
			qwz_decode_pair(d, FREQUENCY_BEAM);
	}

	qwz_write_word(&d->state, d->state.packet.last_entity);
	effect_origin(d, flags, 0);
}

static void
temp_entity(decoder_t *d)
{
	unsigned type = qwz_decode_symbol(d, FREQUENCY_TEMP);

	qwz_write_byte(&d->state, type);

	if (qwz_has_count(type)) {
		qwz_write_byte(
			&d->state, qwz_decode_symbol(d, FREQUENCY_COUNT));
	} else if (qwz_is_beam(type)) {
		beam(d);
	}

	decode_coordinates(d, FREQUENCY_TEMP_COORD, d->state.packet.last_origin,
		COORDINATE_DELTA_MASK);
}

static void
damage(decoder_t *d)
{
	uint16_t origin[3] = {0};

	qwz_write_byte(&d->state, qwz_decode_symbol(d, FREQUENCY_ARMOR));
	qwz_write_byte(&d->state, qwz_decode_symbol(d, FREQUENCY_BLOOD));

	if (!qwz_decode_symbol(d, FREQUENCY_DAMAGE_FROM)) {
		qwz_write_vector(&d->state, origin);
		return;
	}

	memcpy(origin, d->state.packet.players.list[0].origin, sizeof(origin));
	decode_coordinates(
		d, FREQUENCY_DAMAGE_COORD, origin, COORDINATE_DELTA_MASK);
}

static void
nails(decoder_t *d)
{
	unsigned count = qwz_decode_symbol(d, FREQUENCY_NAILS);
	uint8_t projectile[NAIL_PROJECTILE_SIZE];
	unsigned i;
	unsigned j;

	qwz_write_byte(&d->state, count);
	qwz_nail_base(projectile, d->state.packet.players.list[0].origin);

	for (i = 0; i < count; i++) {
		for (j = 0; j < sizeof(projectile); j++) {
			projectile[j] +=
				qwz_decode_symbol(d, FREQUENCY_NAIL + j);
			qwz_write_byte(&d->state, projectile[j]);
		}
	}
}

void
qwz_decode_effect(decoder_t *d, unsigned op)
{
	packet_t *p = &d->state.packet;

	switch (op) {
	case SVC_SOUND:
		sound_effect(d);
		break;

	case SVC_TEMP_ENTITY:
		temp_entity(d);
		break;

	case SVC_DAMAGE:
		damage(d);
		break;

	case SVC_NAILS:
		nails(d);
		break;

	case SVC_MUZZLEFLASH:
		p->last_entity ^= qwz_decode_pair(d, FREQUENCY_BEAM);
		qwz_write_word(&d->state, p->last_entity);
		break;
	}
}
