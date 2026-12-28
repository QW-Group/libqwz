#include <string.h>

#include "binary.h"
#include "encoder.h"
#include "frequency.h"
#include "operations.h"
#include "protocol/parser.h"
#include "qizmo.h"

#define MAX_PACKET_BACK_REFERENCE    30
#define PACKET_ENTITY_MAX_REMOVE_RUN (PACKET_ENTITY_PAYLOAD_FLAG - 1u)

static void
encode_raw_packet(encoder_t *e, const uint8_t *data, size_t size)
{
	qwz_encode_symbol(e, FREQUENCY_MODE, RAW_PACKET_MODE);
	qwz_encode_symbol(e, FREQUENCY_BYTE, (uint8_t)size);
	qwz_encode_symbol(e, FREQUENCY_BYTE, (uint8_t)(size >> 8));
	qwz_encode_bytes(e, FREQUENCY_BYTE, data, size);
}

/* The decoder expects the local player first. Moving it across an
 * intervening service would change which operations the loader defers. */
static int
parse_player_info(encoder_t *e)
{
	qwz_state_t *s = &e->state;
	services_t *list = &e->services;
	unsigned index = s->packet.players.count;
	unsigned flags = qwz_raw_player(s);
	const player_t *p = &s->packet.players.list[index];
	int first_group = !index || list->held == list->count;

	list->held = list->count;

	if (p->slot != s->local_slot || list->primary <= MAX_CLIENTS) {
		return p->slot < MAX_CLIENTS;
	}

	if (!first_group || flags != qwz_player_flags(s, p, 1, 0)) {
		return 0;
	}

	list->primary = index;
	return 1;
}

/* Qizmo stops tracking players after a disconnect. Leaving them in a
 * later raw packet would restore them in the decoder's history. */
static void
strip_players(qwz_state_t *s)
{
	size_t dest = QWD_BODY;

	s->cursor = QWD_BODY;

	while (s->cursor < s->length) {
		size_t start = s->cursor;
		unsigned op = qwz_read_byte(s);

		if (qwz_end_of_services(op)) {
			break;
		}

		qwz_raw_service(s, op);
		if (op == SVC_PLAYERINFO) {
			s->packet.players.count = 0;
			continue;
		}

		memmove(s->record + dest, s->record + start, s->cursor - start);
		dest += s->cursor - start;
	}

	s->length = dest;
}

static int
parse_operation(encoder_t *e, unsigned op, int *has_packet_entities)
{
	qwz_state_t *s = &e->state;
	services_t *list = &e->services;

	/* The loader defers earlier services, so only a snapshot after the
	 * last player satisfies the compressed packet format. */
	if (op == SVC_PLAYERINFO) {
		*has_packet_entities = 0;
		return parse_player_info(e);
	}

	/* Only the Qizmo loader consumes private strings. */
	if (op == SVC_QIZMOSTRING) {
		qwz_read_string(s);
		return 1;
	}

	if (op == SVC_DISCONNECT) {
		s->record[s->cursor - 1] = SVC_NOP;
		e->disconnected = 1;
		return 0;
	}

	list->offsets[list->count++] = (uint16_t)(s->cursor - 1 - QWD_PACKET);

	if (op == SVC_PACKETENTITIES) {
		int ordered = qwz_raw_entities(s, 0);

		*has_packet_entities = 1;
		return ordered && s->packet.players.count;
	}

	qwz_raw_service(s, op);
	return op != SVC_DELTAPACKETENTITIES &&
		qwz_service_kind(op) != SERVICE_RAW;
}

static int
parse_packet(encoder_t *e)
{
	qwz_state_t *s = &e->state;
	services_t *list = &e->services;
	int supported = 1;
	int has_packet_entities = 0;

	list->count = 0;
	list->held = 0;
	list->primary = MAX_CLIENTS + 1;
	s->cursor = QWD_BODY;

	while (s->cursor < s->length) {
		unsigned op = qwz_read_byte(s);

		if (qwz_end_of_services(op)) {
			return 0;
		}

		/* Later packets can refer to this one even if it stays raw. */
		if (!parse_operation(e, op, &has_packet_entities)) {
			supported = 0;
		}
	}

	return supported && has_packet_entities && list->primary <= MAX_CLIENTS;
}

static int
order_players(encoder_t *e)
{
	players_t *players = &e->state.packet.players;
	unsigned index = e->services.primary;
	player_t primary = players->list[index];
	unsigned i;
	unsigned last = NO_PLAYER_INDEX;

	/* A zero delta ends the list, so adjacent repeats need raw mode. */
	for (i = 0; i < players->count; i++) {
		if (i == index) {
			continue;
		}

		if (players->list[i].slot == last) {
			return 0;
		}

		last = players->list[i].slot;
	}

	memmove(players->list + 1, players->list, index * sizeof(primary));
	players->list[0] = primary;

	return 1;
}

static int
plan_packet(encoder_t *e, unsigned mode)
{
	qwz_state_t *s = &e->state;

	if (e->disconnected) {
		strip_players(s);
		return 0;
	}

	if (!parse_packet(e)) {
		return 0;
	}

	if (e->after_demo_set || mode == RAW_PACKET_MODE || mode > UINT8_MAX) {
		return 0;
	}

	/* Reserve a possible PF_MSEC byte for each secondary player so a
	 * valid input packet cannot overflow when reconstructed. */
	if (s->length + s->packet.players.count > sizeof(s->record) + 1) {
		return 0;
	}

	return order_players(e);
}

static unsigned
select_packet_base(encoder_t *e, uint32_t previous_seq)
{
	qwz_state_t *s = &e->state;
	uint32_t distance = s->sequence - previous_seq;

	if (e->reliable_ack || previous_seq >= s->sequence ||
		distance > MAX_PACKET_BACK_REFERENCE ||
		s->sequence <= s->history_after) {
		return 0;
	}

	if (!qwz_select_base(s, distance)) {
		return 0;
	}

	/* A six-bit removal run cannot reach every entity in a larger base. */
	if (s->packet.base->entities.count > PACKET_ENTITY_MAX_REMOVE_RUN) {
		s->packet.base = NULL;
		s->packet.scale = 0;
		return 0;
	}

	return distance;
}

static void
encode_compressed_packet(encoder_t *e, unsigned mode, uint32_t previous_seq)
{
	e->state.sequence &= QW_SEQUENCE_MASK;
	e->state.packet.has_entities = 0;

	qwz_encode_symbol(e, FREQUENCY_MODE, mode);
	qwz_encode_symbol(
		e, FREQUENCY_REFERENCE, select_packet_base(e, previous_seq));
	qwz_encode_players(e);
	qwz_encode_operations(e);
	qwz_encode_symbol(e, FREQUENCY_OPCODE, SVC_BAD);
}

void
qwz_encode_packet(encoder_t *e, const uint8_t *data, size_t size)
{
	qwz_state_t *s = &e->state;
	uint32_t previous_seq = s->sequence;
	uint32_t seq;
	uint32_t ack;
	uint32_t mode;
	int use_compressed;

	if (size < QW_SERVER_PACKET_HEADER_SIZE ||
		qwz_load_u32(data) == QW_CONNECTIONLESS_SEQUENCE) {
		encode_raw_packet(e, data, size);
		return;
	}

	seq = qwz_load_u32(data);
	ack = qwz_load_u32(data + QW_PACKET_ACK_OFFSET);
	mode = (seq - previous_seq) & QW_SEQUENCE_MASK;

	qwz_begin_packet(s);
	s->sequence = seq;
	s->length = QWD_PACKET + size;
	memcpy(s->record + QWD_PACKET, data, size);

	use_compressed = plan_packet(e, mode);
	if (use_compressed) {
		encode_compressed_packet(e, mode, previous_seq);
	} else {
		encode_raw_packet(
			e, s->record + QWD_PACKET, s->length - QWD_PACKET);
	}

	qwz_commit_packet(s, !use_compressed);
	e->reliable_ack = ack > QW_SEQUENCE_MASK && seq <= QW_SEQUENCE_MASK;
}
