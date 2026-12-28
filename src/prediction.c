#include "qizmo.h"
#include "state.h"

/* Convert milliseconds to eighths of a unit. */
#define VELOCITY_TO_COORD_DIVISOR (MILLISECONDS_PER_SECOND / 8)

const unsigned qwz_angle_bits[3] = {U_ANGLE1, U_ANGLE2, U_ANGLE3};

unsigned
qwz_player_flags(
	const qwz_state_t *state, const player_t *p, int primary, unsigned cmd)
{
	unsigned flags = primary ? 0 : PF_MSEC;
	int i;

	if (!primary && (cmd || p->command_msec)) {
		flags |= PF_COMMAND;
	}

	for (i = 0; i < 3; i++) {
		if (p->velocity[i]) {
			flags |= PF_VELOCITY1 << i;
		}
	}

	if (p->model != state->player_model) {
		flags |= PF_MODEL;
	}

	if (p->skin) {
		flags |= PF_SKINNUM;
	}

	if (p->effects) {
		flags |= PF_EFFECTS;
	}

	if (p->weapon) {
		flags |= PF_WEAPONFRAME;
	}

	if (p->motion_mask & PLAYER_DEAD) {
		flags |= PF_DEAD;
	}

	return flags;
}

unsigned
qwz_player_scale(const player_t *p, unsigned elapsed)
{
	int step = p->command_msec;
	int target = (int)elapsed - p->msec;

	if (!step || target <= 2 * step) {
		return step;
	}

	/* Qizmo stops before the target even when it falls on a whole step. */
	return ((target - 1) / step) * step;
}

uint16_t
qwz_predict_origin(const player_t *p, int axis, unsigned scale)
{
	int32_t v = (int16_t)p->velocity[axis] * (int32_t)scale;
	const int bias = VELOCITY_TO_COORD_DIVISOR / 2;

	/* Bias both signs equally before integer division truncates. */
	v += v < 0 ? -bias : bias;
	return p->origin[axis] + v / VELOCITY_TO_COORD_DIVISOR;
}

unsigned
qwz_entity_flags(const entity_t *e, const entity_t *base)
{
	int i;
	unsigned bits = 0;

	if (e->model != base->model) {
		bits |= U_MODEL;
	}

	if (e->frame != base->frame) {
		bits |= U_FRAME;
	}

	if (e->color != base->color) {
		bits |= U_COLORMAP;
	}

	if (e->skin != base->skin) {
		bits |= U_SKIN;
	}

	if (e->effects != base->effects) {
		bits |= U_EFFECTS;
	}

	for (i = 0; i < 3; i++) {
		if (e->origin[i] != base->origin[i]) {
			bits |= U_ORIGIN1 << i;
		}

		if (e->angle[i] != base->angle[i]) {
			bits |= qwz_angle_bits[i];
		}
	}

	if (bits & U_CHECKMOREBITS) {
		bits |= U_MOREBITS;
	}

	return bits;
}

static const uint16_t *
player_origin(const packet_t *p, int use_base)
{
	const players_t *players;
	const player_t *player;

	if (!p->base || !p->base->players.count) {
		return NULL;
	}

	players = use_base ? &p->base->players : &p->players;
	player = qwz_player(players, p->last_entity - 1);
	return player ? player->origin : NULL;
}

static const uint16_t *
entity_origin(
	const entities_t *entities, unsigned number, const uint16_t *baseline)
{
	unsigned i;

	for (i = 0; i < entities->count; i++) {
		const entity_t *e = &entities->list[i];

		if (e->number == number) {
			return e->origin;
		}

		/* Qizmo ignores the baseline when the scan reaches the end. */
		if (e->number > number) {
			return baseline;
		}
	}

	return NULL;
}

/* Sounds refer to the current entity list, beams to the packet base.
 * Either can use the previous effect's coordinates as the starting point. */
const uint16_t *
qwz_effect_reference(const qwz_state_t *state, unsigned flags, int sound)
{
	const packet_t *p = &state->packet;
	unsigned number = p->last_entity;
	const uint16_t *base;

	if ((flags & COORDINATE_LAST_REFERENCE) || !number ||
		number >= ENTITIES) {
		return NULL;
	}

	if (number <= MAX_CLIENTS) {
		return player_origin(
			p, sound && (flags & SOUND_BASE_PLAYER_REFERENCE));
	}

	if (!sound) {
		return p->base ? entity_origin(&p->base->entities, number, NULL)
			       : NULL;
	}

	if (!p->has_entities) {
		return NULL;
	}

	base = state->baselines[number].origin;
	if (!base[0] && !base[1] && !base[2]) {
		base = NULL;
	}

	return entity_origin(&p->entities, number, base);
}

void
qwz_nail_base(uint8_t projectile[NAIL_PROJECTILE_SIZE], const uint16_t pos[3])
{
	/* Two 12-bit positions share the middle byte of a packed nail. */
	projectile[0] = pos[0] >> 4;
	projectile[1] = (pos[1] & 0xf0) | (pos[0] >> 12);
	projectile[2] = pos[1] >> 8;
	projectile[3] = pos[2] >> 4;
	projectile[4] = (pos[2] >> 12) | (pos[2] & 0x8000 ? 0xf0 : 0);
	projectile[5] = 0;
}
