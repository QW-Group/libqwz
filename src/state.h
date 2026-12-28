#ifndef QWZ_STATE_H
#define QWZ_STATE_H

#include <stdint.h>

#include "codec.h"
#include "protocol.h"

#define PACKET_SIZE                UINT16_MAX
#define PACKET_HISTORY_SIZE        32
#define COMMAND_SCALE_HISTORY_SIZE 64

#define BYTE_VALUE_COUNT           (UINT8_MAX + 1)
#define PLAYER_NAME_SIZE           256
#define MAX_LIST_CHUNKS            8

typedef struct {
	uint8_t start;
	uint8_t indices[UINT8_MAX];
	unsigned count;
} chunk_t;

typedef struct {
	unsigned count;
	chunk_t chunks[MAX_LIST_CHUNKS];

	uint8_t remap[BYTE_VALUE_COUNT];
	uint8_t direct[BYTE_VALUE_COUNT];
} precache_t;

typedef struct {
	uint16_t mask;
	uint16_t angles[3];
	uint16_t angle_deltas[3];
	uint16_t movement[3];

	uint8_t buttons;
	uint8_t impulse;
	uint8_t msec;
} command_t;

typedef struct {
	uint8_t origin_mask;
	uint8_t command_mask;
	uint8_t state_mask;
	uint8_t motion_mask;

	uint16_t origin[3];
	uint16_t angle[2];
	uint16_t move[2];
	uint16_t up;
	uint16_t velocity[3];

	uint16_t angle_delta[2];
	uint16_t velocity_delta[3];

	uint8_t frame;
	uint8_t slot;

	uint8_t buttons;
	uint8_t impulse;
	uint8_t command_msec;
	uint8_t msec;

	uint8_t model;
	uint8_t skin;
	uint8_t effects;
	uint8_t weapon;
} player_t;

typedef struct {
	unsigned count;
	player_t list[MAX_CLIENTS + 1];
} players_t;

typedef struct {
	uint16_t number;
	uint16_t mask;

	uint8_t model;
	uint8_t frame;
	uint8_t color;
	uint8_t skin;
	uint8_t effects;

	uint8_t angle[3];
	uint16_t origin[3];
	uint16_t origin_delta[3];
	uint8_t angle_delta[3];
} entity_t;

typedef struct {
	unsigned count;
	entity_t list[ENTITIES];
} entities_t;

/* A raw packet can supply players and entities for different history slots.
 * Keep independent tags so a stale snapshot cannot satisfy a back reference. */
typedef struct {
	uint32_t player_seq;
	uint32_t entity_seq;
	int has_players;
	int has_entities;

	players_t players;
	entities_t entities;
} snapshot_t;

typedef struct {
	players_t players;
	entities_t entities;
	int has_entities;

	const snapshot_t *base;
	unsigned scale;

	uint16_t last_entity;
	uint16_t last_origin[3];
	uint8_t last_slot;
	uint8_t last_ping;
	uint8_t last_loss;
} packet_t;

typedef struct {
	qwz_codec_t codec;

	/* A packet length is only known after all its services expand. */
	uint8_t record[QWD_PACKET + PACKET_SIZE];
	size_t length;
	size_t cursor;

	uint32_t sequence;
	uint32_t command_sequence;

	uint32_t timestamp_millis;
	uint8_t timestamp_delta;

	command_t command;
	uint8_t scales[COMMAND_SCALE_HISTORY_SIZE];
	uint32_t scale_tags[COMMAND_SCALE_HISTORY_SIZE];

	uint8_t local_slot;
	uint8_t player_model;
	unsigned protocol;
	char names[MAX_CLIENTS][PLAYER_NAME_SIZE];

	precache_t models;
	precache_t sounds;

	entity_t baselines[ENTITIES];
	snapshot_t history[PACKET_HISTORY_SIZE];

	entities_t raw_entities[BYTE_VALUE_COUNT];
	int raw_valid[BYTE_VALUE_COUNT];
	uint32_t history_after;

	packet_t packet;
} qwz_state_t;

void qwz_init_state(qwz_state_t *state);
void qwz_reset_entity_history(qwz_state_t *state);
void qwz_commit_command_scale(qwz_state_t *state);

void qwz_begin_packet(qwz_state_t *state);
int qwz_select_base(qwz_state_t *state, unsigned distance);
void qwz_commit_packet(qwz_state_t *state, int raw);

const player_t *qwz_player(const players_t *players, unsigned slot);
player_t *qwz_add_player(qwz_state_t *state, uint8_t slot);
entity_t *qwz_append_entity(qwz_state_t *state, const entity_t *src);

void qwz_identity(qwz_state_t *state, unsigned op);
void qwz_read_list(qwz_state_t *state, int model);
void qwz_rebuild_remaps(qwz_state_t *state);

unsigned qwz_player_flags(
	const qwz_state_t *state, const player_t *p, int primary, unsigned cmd);
unsigned qwz_player_scale(const player_t *p, unsigned elapsed);
uint16_t qwz_predict_origin(const player_t *p, int axis, unsigned scale);
unsigned qwz_entity_flags(const entity_t *e, const entity_t *base);

const uint16_t *qwz_effect_reference(
	const qwz_state_t *state, unsigned flags, int sound);
void qwz_nail_base(
	uint8_t projectile[NAIL_PROJECTILE_SIZE], const uint16_t pos[3]);

#endif
