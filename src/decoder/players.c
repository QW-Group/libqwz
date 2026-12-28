#include <string.h>

#include "binary.h"
#include "decoder.h"
#include "frequency.h"
#include "qizmo.h"

/* Buttons affect future predictions even though Qizmo omits them from
 * the reconstructed player command. */
static unsigned
command_flags(const player_t *p)
{
	unsigned cmd = 0;

	if (p->angle[1]) {
		cmd |= CM_ANGLE1;
	}

	if (p->angle[0]) {
		cmd |= CM_ANGLE2;
	}

	if (p->move[0]) {
		cmd |= CM_FORWARD;
	}

	if (p->move[1]) {
		cmd |= CM_SIDE;
	}

	if (p->up) {
		cmd |= CM_UP;
	}

	if (p->impulse) {
		cmd |= CM_IMPULSE;
	}

	return cmd;
}

static void
write_command(qwz_state_t *state, const player_t *p, unsigned cmd)
{
	qwz_write_byte(state, cmd);

	if (cmd & CM_ANGLE1) {
		qwz_write_word(state, p->angle[1]);
	}

	if (cmd & CM_ANGLE2) {
		qwz_write_word(state, p->angle[0]);
	}

	if (cmd & CM_FORWARD) {
		qwz_write_word(state, p->move[0]);
	}

	if (cmd & CM_SIDE) {
		qwz_write_word(state, p->move[1]);
	}

	if (cmd & CM_UP) {
		qwz_write_word(state, p->up);
	}

	if (cmd & CM_IMPULSE) {
		qwz_write_byte(state, p->impulse);
	}

	qwz_write_byte(state, p->command_msec);
}

static void
write_player(qwz_state_t *state, const player_t *p, int primary)
{
	unsigned cmd = primary ? 0 : command_flags(p);
	unsigned flags = qwz_player_flags(state, p, primary, cmd);
	int i;

	qwz_write_byte(state, p->slot);
	qwz_write_word(state, flags);
	qwz_write_vector(state, p->origin);
	qwz_write_byte(state, p->frame);

	if (flags & PF_MSEC) {
		qwz_write_byte(state, p->msec);
	}

	if (flags & PF_COMMAND) {
		write_command(state, p, cmd);
	}

	for (i = 0; i < 3; i++) {
		if (flags & (PF_VELOCITY1 << i)) {
			qwz_write_word(state, p->velocity[i]);
		}
	}

	if (flags & PF_MODEL) {
		qwz_write_byte(state, p->model);
	}

	if (flags & PF_SKINNUM) {
		qwz_write_byte(state, p->skin);
	}

	if (flags & PF_EFFECTS) {
		qwz_write_byte(state, p->effects);
	}

	if (flags & PF_WEAPONFRAME) {
		qwz_write_byte(state, p->weapon);
	}
}

static void
update_origin(decoder_t *d, player_t *p, unsigned scale)
{
	int i;

	for (i = 0; i < 3; i++) {
		p->origin[i] = qwz_predict_origin(p, i, scale);
		p->origin[i] += qwz_decode_delta(
			d, FREQUENCY_ORIGIN + 2 * i, p->origin_mask >> (2 * i));
	}

	if (p->origin_mask & PLAYER_FRAME_DELTA) {
		p->frame += qwz_decode_symbol(d, FREQUENCY_FRAME);
	}

	p->origin_mask &= PLAYER_ORIGIN_HISTORY_MASK;
}

static void
update_command(decoder_t *d, player_t *p)
{
	int i;

	for (i = 0; i < 2; i++) {
		p->angle_delta[i] +=
			qwz_decode_delta(d, FREQUENCY_ANGLE_MOVE + 2 * i,
				p->command_mask >> (2 * i));
		p->angle[i] += p->angle_delta[i];
	}

	for (i = 0; i < 2; i++) {
		p->move[i] +=
			qwz_decode_delta(d, FREQUENCY_ANGLE_MOVE + 4 + 2 * i,
				p->command_mask >> (4 + 2 * i));
	}

	p->up += qwz_decode_delta(d, FREQUENCY_ROLL, p->state_mask);

	if (p->state_mask & PLAYER_BUTTONS_XOR) {
		p->buttons ^= qwz_decode_symbol(d, FREQUENCY_BUTTONS);
	}

	if (p->state_mask & PLAYER_IMPULSE_SET) {
		p->impulse = qwz_decode_symbol(d, FREQUENCY_IMPULSE);
	}

	if (p->state_mask & PLAYER_COMMAND_MSEC_DELTA) {
		p->command_msec += qwz_decode_symbol(d, FREQUENCY_COMMAND_MSEC);
	}
}

static void
update_state(decoder_t *d, player_t *p)
{
	if (p->state_mask & PLAYER_MODEL_REMAP) {
		p->model =
			d->state.models
				.remap[qwz_decode_symbol(d, FREQUENCY_MODEL)];
	}

	if (p->state_mask & PLAYER_SKIN_NUM_SET) {
		p->skin = qwz_decode_symbol(d, FREQUENCY_SKIN);
	}

	if (p->state_mask & PLAYER_EFFECTS_XOR) {
		p->effects ^= qwz_decode_symbol(d, FREQUENCY_EFFECTS);
	}

	p->state_mask &= PLAYER_STATE_HISTORY_MASK;
}

static void
update_motion(decoder_t *d, player_t *p)
{
	int i;

	for (i = 0; i < 3; i++) {
		p->velocity_delta[i] += qwz_decode_delta(d,
			FREQUENCY_VELOCITY + 2 * i, p->motion_mask >> (2 * i));
		p->velocity[i] += p->velocity_delta[i];
	}

	if (p->motion_mask & PLAYER_WEAPON_FRAME_DELTA) {
		p->weapon += qwz_decode_symbol(d, FREQUENCY_WEAPON);
	}

	p->motion_mask &= PLAYER_MOTION_HISTORY_MASK;
}

static void
update_player(decoder_t *d, player_t *p, unsigned scale, int primary)
{
	if (primary) {
		p->origin_mask ^=
			qwz_decode_symbol(d, FREQUENCY_PRIMARY_ORIGIN);
		p->state_mask ^= qwz_decode_symbol(d, FREQUENCY_PRIMARY_STATE);
		p->motion_mask ^=
			qwz_decode_symbol(d, FREQUENCY_PRIMARY_MOTION);
	} else {
		p->origin_mask ^= qwz_decode_symbol(d, FREQUENCY_ORIGIN_MASK);
		p->command_mask ^= qwz_decode_symbol(d, FREQUENCY_COMMAND_MASK);
		p->state_mask ^= qwz_decode_symbol(d, FREQUENCY_STATE_MASK);
		p->motion_mask ^= qwz_decode_symbol(d, FREQUENCY_MOTION_MASK);
	}

	update_origin(d, p, scale);
	if (!primary) {
		update_command(d, p);
	}

	update_state(d, p);
	update_motion(d, p);
}

static player_t *
start_player(decoder_t *d, uint8_t slot, int primary)
{
	packet_t *packet = &d->state.packet;
	const snapshot_t *base = packet->base;
	const player_t *prior = base ? qwz_player(&base->players, slot) : NULL;
	player_t *p = qwz_add_player(&d->state, slot);

	if (prior) {
		*p = *prior;
	} else if (!primary) {
		memcpy(p->origin, packet->players.list[0].origin,
			sizeof(p->origin));
	}

	return p;
}

int
qwz_decode_primary_player(decoder_t *d)
{
	packet_t *packet = &d->state.packet;
	unsigned distance = qwz_decode_symbol(d, FREQUENCY_REFERENCE);
	player_t *p;

	if (distance && !qwz_select_base(&d->state, distance)) {
		return 0;
	}

	p = start_player(d, d->state.local_slot, 1);
	update_player(d, p, packet->scale, 1);

	qwz_write_byte(&d->state, SVC_PLAYERINFO);
	write_player(&d->state, p, 1);

	memcpy(packet->last_origin, p->origin, sizeof(p->origin));

	return 1;
}

static void
secondary_player(decoder_t *d, int first)
{
	packet_t *packet = &d->state.packet;
	player_t *p = start_player(d, packet->last_slot, 0);
	unsigned msec = qwz_decode_symbol(d, FREQUENCY_MSEC);

	if (!(msec & PLAYER_MSEC_SHORTCUT)) {
		unsigned scale = qwz_player_scale(p, msec + packet->scale);

		update_player(d, p, scale, 0);
	}

	p->msec = msec & PLAYER_MSEC_MASK;

	if (!first) {
		qwz_write_byte(&d->state, SVC_PLAYERINFO);
	}

	write_player(&d->state, p, 0);
}

int
qwz_decode_player_info_deltas(decoder_t *d)
{
	packet_t *packet = &d->state.packet;
	int first = 1;
	unsigned delta;

	while ((delta = qwz_decode_symbol(d, FREQUENCY_PLAYER_DELTA)) != 0) {
		packet->last_slot += delta;
		if (packet->last_slot >= MAX_CLIENTS) {
			return 0;
		}

		secondary_player(d, first);
		first = 0;
	}

	return 1;
}
