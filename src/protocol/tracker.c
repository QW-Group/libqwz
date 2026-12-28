#include <string.h>

#include "binary.h"
#include "operations.h"
#include "parser.h"
#include "qizmo.h"

static void
server_data(qwz_state_t *state)
{
	state->protocol = qwz_load_u32(qwz_read_bytes(state, 4));
	if (state->protocol != PROTOCOL_VERSION_QW210 &&
		state->protocol != PROTOCOL_VERSION_QW221 &&
		state->protocol != PROTOCOL_VERSION_QW230) {
		qwz_fail(&state->codec, QWZ_ERR_PROTOCOL);
	}

	qwz_read_bytes(state, 4);
	qwz_read_string(state);
	state->local_slot = qwz_read_byte(state) & QW_SERVER_DATA_PLAYER_MASK;
	memset(state->names, 0, sizeof(state->names));
	qwz_read_string(state);
	qwz_read_bytes(state, QW_MOVEVARS_SIZE);
}

static void
stuff_text(qwz_state_t *state)
{
	static const char prespawn[] = "cmd prespawn";
	static const char spawn[] = "cmd spawn";
	const char *s = qwz_read_string(state);

	if (!strncmp(s, prespawn, sizeof(prespawn) - 1) ||
		!strncmp(s, spawn, sizeof(spawn) - 1)) {
		qwz_rebuild_remaps(state);
	}
}

static void
skip_temp_entity(qwz_state_t *state)
{
	unsigned type = qwz_read_byte(state);

	if (qwz_is_beam(type)) {
		qwz_read_bytes(state, TEMP_ENTITY_BEAM_PAYLOAD_SIZE);
		return;
	}

	qwz_read_bytes(
		state, COORDINATE_TRIPLET_SIZE + (qwz_has_count(type) ? 1 : 0));
}

static void
skip_client_data(qwz_state_t *state)
{
	unsigned bits = qwz_read_word(state) & CLIENT_DATA_BYTE_MASK;

	while (bits) {
		qwz_read_byte(state);
		bits &= bits - 1;
	}

	qwz_read_bytes(state, CLIENT_DATA_FIXED_SIZE);
}

static int
fixed_size(unsigned op)
{
	switch (op) {
	case SVC_SIGNONNUM:
	case SVC_CHOKECOUNT:
		return 1;

	case SVC_UPDATESTAT:
	case SVC_SETVIEW:
	case SVC_UPDATECOLORS:
	case SVC_MUZZLEFLASH:
	case SVC_UPDATEPL:
		return 2;

	case SVC_UPDATEFRAGS:
	case SVC_UPDATEPING:
		return 3;

	case SVC_VERSION:
	case SVC_TIME:
		return 4;

	case SVC_UPDATESTATLONG:
		return 5;

	case SVC_DAMAGE:
		return 8;

	case SVC_PARTICLE:
		return 11;

	case SVC_SPAWNSTATIC:
		return 13;

	case SVC_QIZMOVOICE:
		return SVC_QIZMOVOICE_PAYLOAD_SIZE;

	default:
		return qwz_literal_size(op);
	}
}

static void
skip_fixed(qwz_state_t *state, unsigned op)
{
	int size = fixed_size(op);

	if (size < 0) {
		qwz_fail(&state->codec, QWZ_ERR_RAW_OPCODE);
	}

	qwz_read_bytes(state, size);
}

static void
skip_sound(qwz_state_t *state)
{
	unsigned channel = qwz_read_word(state);
	unsigned size = 1 + COORDINATE_TRIPLET_SIZE;

	if (channel & SND_VOLUME) {
		size++;
	}

	if (channel & SND_ATTENUATION) {
		size++;
	}

	qwz_read_bytes(state, size);
}

static void
skip_service(qwz_state_t *state, unsigned op)
{
	unsigned size;

	switch (op) {
	case SVC_PRINT:
	case SVC_LIGHTSTYLE:
		qwz_read_byte(state);
		qwz_read_string(state);
		break;

	case SVC_SERVERINFO:
		qwz_read_string(state);
		qwz_read_string(state);
		break;

	case SVC_CENTERPRINT:
	case SVC_FINALE:
	case SVC_QIZMOSTRING:
		qwz_read_string(state);
		break;

	case SVC_SOUND:
		skip_sound(state);
		break;

	case SVC_TEMP_ENTITY:
		skip_temp_entity(state);
		break;

	case SVC_NAILS:
		qwz_read_bytes(
			state, qwz_read_byte(state) * NAIL_PROJECTILE_SIZE);
		break;

	case SVC_DOWNLOAD:
		size = qwz_read_word(state);
		qwz_read_bytes(state, size == UINT16_MAX ? 1 : 1 + size);
		break;

	case SVC_CLIENTDATA:
		skip_client_data(state);
		break;

	default:
		skip_fixed(state, op);
	}
}

void
qwz_raw_service(qwz_state_t *state, unsigned op)
{
	switch (op) {
	case SVC_SERVERDATA:
		server_data(state);
		state->history_after = (state->sequence & QW_SEQUENCE_MASK) +
			PACKET_HISTORY_SIZE;
		break;

	case SVC_MODELLIST:
	case SVC_SOUNDLIST:
		qwz_read_list(state, op == SVC_MODELLIST);
		break;

	case SVC_STUFFTEXT:
		stuff_text(state);
		break;

	case SVC_UPDATENAME:
	case SVC_UPDATEUSERINFO:
	case SVC_SETINFO:
		qwz_identity(state, op);
		break;

	case SVC_SPAWNBASELINE:
		qwz_raw_baseline(state);
		break;

	case SVC_PLAYERINFO:
		qwz_raw_player(state);
		break;

	case SVC_PACKETENTITIES:
	case SVC_DELTAPACKETENTITIES:
		qwz_raw_entities(state, op == SVC_DELTAPACKETENTITIES);
		break;

	default:
		skip_service(state, op);
	}
}

/* Later compressed packets may refer to players or entities seen only
 * in raw packets, even though their bytes need no decompression. */
void
qwz_raw_packet(qwz_state_t *state)
{
	state->cursor = QWD_BODY;

	while (state->cursor < state->length) {
		unsigned op = qwz_read_byte(state);

		if (qwz_end_of_services(op)) {
			break;
		}

		qwz_raw_service(state, op);
	}
}
