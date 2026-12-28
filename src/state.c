#include <string.h>

#include "qizmo.h"
#include "state.h"

#define INITIAL_IMPULSE 8

void
qwz_init_state(qwz_state_t *state)
{
	state->command.impulse = INITIAL_IMPULSE;
	memset(state->scales, 1, sizeof(state->scales));
	qwz_rebuild_remaps(state);
}

void
qwz_reset_entity_history(qwz_state_t *state)
{
	int i;

	memset(state->baselines, 0, sizeof(state->baselines));

	for (i = 0; i < PACKET_HISTORY_SIZE; i++) {
		state->history[i].has_entities = 0;
	}

	for (i = 0; i < BYTE_VALUE_COUNT; i++) {
		state->raw_entities[i].count = 0;
		state->raw_valid[i] = 0;
	}
}

void
qwz_commit_command_scale(qwz_state_t *state)
{
	unsigned index;

	state->command_sequence++;
	index = state->command_sequence % COMMAND_SCALE_HISTORY_SIZE;
	state->scales[index] = state->command.msec;
	state->scale_tags[index] = state->command_sequence;
}

void
qwz_begin_packet(qwz_state_t *state)
{
	packet_t *p = &state->packet;

	p->players.count = 0;
	p->has_entities = 0;
	p->base = NULL;
	p->scale = 0;

	p->last_entity = 0;
	p->last_slot = NO_PLAYER_INDEX;
	p->last_ping = NO_PLAYER_INDEX;
	p->last_loss = NO_PLAYER_INDEX;
}

int
qwz_select_base(qwz_state_t *state, unsigned distance)
{
	uint32_t seq = state->sequence - distance;
	const snapshot_t *base = &state->history[seq % PACKET_HISTORY_SIZE];
	unsigned scale_index = seq % COMMAND_SCALE_HISTORY_SIZE;

	/* Sequence tags prevent stale matches in reused ring slots. */
	if (!base->has_entities || base->entity_seq != seq ||
		!base->has_players || base->player_seq != seq ||
		state->scale_tags[scale_index] != seq) {
		return 0;
	}

	state->packet.base = base;
	state->packet.scale = state->scales[scale_index] * distance;

	return 1;
}

static void
copy_entities(entities_t *dest, const entities_t *src)
{
	if (dest == src) {
		return;
	}

	dest->count = src->count;
	memcpy(dest->list, src->list, src->count * sizeof(*src->list));
}

void
qwz_commit_packet(qwz_state_t *state, int raw)
{
	const packet_t *p = &state->packet;
	uint32_t seq = state->sequence;
	snapshot_t *dest;

	if (raw && p->players.count && state->command_sequence) {
		seq = state->command_sequence + 1;
	}

	dest = &state->history[seq % PACKET_HISTORY_SIZE];
	dest->players = p->players;
	dest->player_seq = seq;
	dest->has_players = 1;

	if (!p->has_entities && !p->base) {
		return;
	}

	copy_entities(&dest->entities,
		p->has_entities ? &p->entities : &p->base->entities);
	dest->has_entities = 1;
	dest->entity_seq = seq;

	if (raw) {
		uint8_t index = (uint8_t)state->sequence;

		state->raw_valid[index] = 1;
		copy_entities(&state->raw_entities[index], &p->entities);
	}
}

const player_t *
qwz_player(const players_t *players, unsigned slot)
{
	unsigned i;

	for (i = 0; i < players->count; i++) {
		if (players->list[i].slot == slot) {
			return &players->list[i];
		}
	}

	return NULL;
}

player_t *
qwz_add_player(qwz_state_t *state, uint8_t slot)
{
	players_t *players = &state->packet.players;
	player_t *p;

	if (players->count >= MAX_CLIENTS + 1) {
		qwz_fail(&state->codec, QWZ_ERR_PLAYER_COUNT);
	}

	p = &players->list[players->count++];
	memset(p, 0, sizeof(*p));
	p->slot = slot;
	p->model = state->player_model;

	return p;
}

entity_t *
qwz_append_entity(qwz_state_t *state, const entity_t *src)
{
	entities_t *out = &state->packet.entities;
	entity_t *dest;

	if (out->count >= ENTITIES) {
		qwz_fail(&state->codec, QWZ_ERR_ENTITY_COUNT);
	}

	dest = &out->list[out->count++];
	*dest = *src;

	return dest;
}
