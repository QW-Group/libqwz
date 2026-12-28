#include <string.h>

#include "encoder.h"
#include "frequency.h"
#include "qizmo.h"

typedef struct {
	uint16_t origin[3];
	uint16_t velocity[3];
	uint16_t angle[2];
	uint16_t move[2];
	uint16_t up;
} changes_t;

static void
plan_motion(
	player_t *p, const player_t *base, unsigned scale, changes_t *change)
{
	int i;

	for (i = 0; i < 3; i++) {
		uint16_t predicted = qwz_predict_origin(base, i, scale);

		change->origin[i] = qwz_pack_delta(p->origin[i] - predicted);
		p->origin_mask |= qwz_delta_mask(change->origin[i]) << (2 * i);

		p->velocity_delta[i] = p->velocity[i] - base->velocity[i];
		change->velocity[i] = qwz_pack_delta(
			p->velocity_delta[i] - base->velocity_delta[i]);
		p->motion_mask |= qwz_delta_mask(change->velocity[i])
			<< (2 * i);
	}

	if (p->frame != base->frame) {
		p->origin_mask |= PLAYER_FRAME_DELTA;
	}

	if (p->weapon != base->weapon) {
		p->motion_mask |= PLAYER_WEAPON_FRAME_DELTA;
	}
}

static void
plan_command(player_t *p, const player_t *base, changes_t *change)
{
	int i;

	for (i = 0; i < 2; i++) {
		p->angle_delta[i] = p->angle[i] - base->angle[i];
		change->angle[i] = qwz_pack_delta(
			p->angle_delta[i] - base->angle_delta[i]);
		p->command_mask |= qwz_delta_mask(change->angle[i]) << (2 * i);

		change->move[i] = qwz_pack_delta(p->move[i] - base->move[i]);
		p->command_mask |= qwz_delta_mask(change->move[i])
			<< (4 + 2 * i);
	}

	change->up = qwz_pack_delta(p->up - base->up);
	p->state_mask = qwz_delta_mask(change->up);

	if (p->buttons != base->buttons) {
		p->state_mask |= PLAYER_BUTTONS_XOR;
	}

	if (p->impulse != base->impulse) {
		p->state_mask |= PLAYER_IMPULSE_SET;
	}

	if (p->command_msec != base->command_msec) {
		p->state_mask |= PLAYER_COMMAND_MSEC_DELTA;
	}
}

static void
emit_masks(encoder_t *e, player_t *p, const player_t *base, int primary)
{
	if (p->model != base->model) {
		p->state_mask |= PLAYER_MODEL_REMAP;
	}

	if (p->skin != base->skin) {
		p->state_mask |= PLAYER_SKIN_NUM_SET;
	}

	if (p->effects != base->effects) {
		p->state_mask |= PLAYER_EFFECTS_XOR;
	}

	if (primary) {
		qwz_encode_symbol(e, FREQUENCY_PRIMARY_ORIGIN,
			p->origin_mask ^ base->origin_mask);
		qwz_encode_symbol(e, FREQUENCY_PRIMARY_STATE,
			p->state_mask ^ base->state_mask);
		qwz_encode_symbol(e, FREQUENCY_PRIMARY_MOTION,
			p->motion_mask ^ base->motion_mask);
		return;
	}

	qwz_encode_symbol(
		e, FREQUENCY_ORIGIN_MASK, p->origin_mask ^ base->origin_mask);
	qwz_encode_symbol(e, FREQUENCY_COMMAND_MASK,
		p->command_mask ^ base->command_mask);
	qwz_encode_symbol(
		e, FREQUENCY_STATE_MASK, p->state_mask ^ base->state_mask);
	qwz_encode_symbol(
		e, FREQUENCY_MOTION_MASK, p->motion_mask ^ base->motion_mask);
}

static void
emit_command(encoder_t *e, const player_t *p, const player_t *base,
	const changes_t *change)
{
	int i;

	for (i = 0; i < 2; i++) {
		qwz_encode_delta(
			e, FREQUENCY_ANGLE_MOVE + 2 * i, change->angle[i]);
	}

	for (i = 0; i < 2; i++) {
		qwz_encode_delta(
			e, FREQUENCY_ANGLE_MOVE + 4 + 2 * i, change->move[i]);
	}

	qwz_encode_delta(e, FREQUENCY_ROLL, change->up);

	if (p->state_mask & PLAYER_BUTTONS_XOR) {
		qwz_encode_symbol(
			e, FREQUENCY_BUTTONS, p->buttons ^ base->buttons);
	}

	if (p->state_mask & PLAYER_IMPULSE_SET) {
		qwz_encode_symbol(e, FREQUENCY_IMPULSE, p->impulse);
	}

	if (p->state_mask & PLAYER_COMMAND_MSEC_DELTA) {
		qwz_encode_symbol(e, FREQUENCY_COMMAND_MSEC,
			(uint8_t)(p->command_msec - base->command_msec));
	}
}

static void
emit_state(encoder_t *e, const player_t *p, const player_t *base,
	const changes_t *change)
{
	int i;

	if (p->state_mask & PLAYER_MODEL_REMAP) {
		qwz_encode_symbol(
			e, FREQUENCY_MODEL, e->state.models.direct[p->model]);
	}

	if (p->state_mask & PLAYER_SKIN_NUM_SET) {
		qwz_encode_symbol(e, FREQUENCY_SKIN, p->skin);
	}

	if (p->state_mask & PLAYER_EFFECTS_XOR) {
		qwz_encode_symbol(
			e, FREQUENCY_EFFECTS, p->effects ^ base->effects);
	}

	for (i = 0; i < 3; i++) {
		qwz_encode_delta(
			e, FREQUENCY_VELOCITY + 2 * i, change->velocity[i]);
	}

	if (p->motion_mask & PLAYER_WEAPON_FRAME_DELTA) {
		qwz_encode_symbol(e, FREQUENCY_WEAPON,
			(uint8_t)(p->weapon - base->weapon));
	}
}

static void
emit_changes(encoder_t *e, player_t *p, const player_t *base, int primary)
{
	unsigned scale = e->state.packet.scale;
	changes_t change;
	int i;

	memset(&change, 0, sizeof(change));

	if (!primary) {
		scale = qwz_player_scale(base, scale + p->msec);
		plan_command(p, base, &change);
	}

	plan_motion(p, base, scale, &change);
	emit_masks(e, p, base, primary);

	for (i = 0; i < 3; i++) {
		qwz_encode_delta(e, FREQUENCY_ORIGIN + 2 * i, change.origin[i]);
	}

	if (p->origin_mask & PLAYER_FRAME_DELTA) {
		qwz_encode_symbol(
			e, FREQUENCY_FRAME, (uint8_t)(p->frame - base->frame));
	}

	if (!primary) {
		emit_command(e, p, base, &change);
	}

	emit_state(e, p, base, &change);

	/* Retaining one-shot flags would skew the next mask XOR. */
	p->origin_mask &= PLAYER_ORIGIN_HISTORY_MASK;
	p->state_mask &= PLAYER_STATE_HISTORY_MASK;
	p->motion_mask &= PLAYER_MOTION_HISTORY_MASK;
}

/* Qizmo tests for an unchanged player before reserving the high msec
 * bit for the shortcut. Predictor history is invisible to this test. */
static int
shortcut(const player_t *p, const player_t *base)
{
	return p->msec > base->msec && p->slot == base->slot &&
		!memcmp(p->origin, base->origin, sizeof(p->origin)) &&
		!memcmp(p->angle, base->angle, sizeof(p->angle)) &&
		!memcmp(p->move, base->move, sizeof(p->move)) &&
		!memcmp(p->velocity, base->velocity, sizeof(p->velocity)) &&
		p->frame == base->frame && p->up == base->up &&
		p->impulse == base->impulse && p->buttons == base->buttons &&
		p->command_msec == base->command_msec &&
		p->model == base->model && p->skin == base->skin &&
		p->effects == base->effects && p->weapon == base->weapon;
}

static const player_t *
player_base(const qwz_state_t *s, unsigned slot, int primary, player_t *initial)
{
	const packet_t *packet = &s->packet;

	if (packet->base) {
		const player_t *prior =
			qwz_player(&packet->base->players, slot);

		if (prior) {
			return prior;
		}
	}

	memset(initial, 0, sizeof(*initial));
	initial->model = s->player_model;
	initial->slot = slot;

	if (!primary) {
		memcpy(initial->origin, packet->last_origin,
			sizeof(initial->origin));
	}

	return initial;
}

static int
encode_player(encoder_t *e, player_t *p, int primary)
{
	player_t initial;
	const player_t *base =
		player_base(&e->state, p->slot, primary, &initial);
	uint8_t msec = p->msec & PLAYER_MSEC_MASK;

	if (!primary && shortcut(p, base)) {
		qwz_encode_symbol(
			e, FREQUENCY_MSEC, msec | PLAYER_MSEC_SHORTCUT);
		*p = *base;
		p->msec = msec;
		return 1;
	}

	if (!primary) {
		p->msec = msec;
		qwz_encode_symbol(e, FREQUENCY_MSEC, msec);
	}

	emit_changes(e, p, base, primary);
	return 0;
}

void
qwz_encode_players(encoder_t *e)
{
	packet_t *packet = &e->state.packet;
	players_t *players = &packet->players;
	unsigned i;

	encode_player(e, players->list, 1);
	memcpy(packet->last_origin, players->list[0].origin,
		sizeof(packet->last_origin));

	if (players->count == 1) {
		return;
	}

	qwz_encode_symbol(e, FREQUENCY_OPCODE, SVC_PLAYERINFO);

	for (i = 1; i < players->count; i++) {
		player_t *p = &players->list[i];

		qwz_encode_symbol(e, FREQUENCY_PLAYER_DELTA,
			(uint8_t)(p->slot - packet->last_slot));
		packet->last_slot = p->slot;

		/* Qizmo starts a new group after a shortcut. Its first slot
		 * delta still refers to the previous group. */
		if (encode_player(e, p, 0) && i + 1 < players->count) {
			qwz_encode_symbol(e, FREQUENCY_PLAYER_DELTA, 0);
			qwz_encode_symbol(e, FREQUENCY_OPCODE, SVC_PLAYERINFO);
		}
	}

	qwz_encode_symbol(e, FREQUENCY_PLAYER_DELTA, 0);
}
