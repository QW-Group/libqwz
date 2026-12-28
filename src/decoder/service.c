#include "binary.h"
#include "decoder.h"
#include "frequency.h"
#include "operations.h"
#include "qizmo.h"

static void
fields(decoder_t *d, unsigned row, unsigned count)
{
	while (count--) {
		qwz_write_byte(&d->state, qwz_decode_symbol(d, row++));
	}
}

static void
slot_delta(decoder_t *d, uint8_t *previous)
{
	*previous += qwz_decode_symbol(d, FREQUENCY_SLOT_DELTA);
	qwz_write_byte(&d->state, *previous);
}

static void
status_service(decoder_t *d, unsigned op)
{
	packet_t *p = &d->state.packet;

	switch (op) {
	case SVC_UPDATEPING:
		slot_delta(d, &p->last_ping);
		fields(d, FREQUENCY_PING, 2);
		break;

	case SVC_UPDATEPL:
		slot_delta(d, &p->last_loss);
		fields(d, FREQUENCY_LOSS, 1);
		break;

	case SVC_UPDATEFRAGS:
		fields(d, FREQUENCY_SLOT, 1);
		fields(d, FREQUENCY_FRAGS, 2);
		break;

	case SVC_UPDATESTAT:
		fields(d, FREQUENCY_STAT, 2);
		break;

	case SVC_UPDATESTATLONG:
		fields(d, FREQUENCY_STAT_LONG, 5);
		break;

	case SVC_CHOKECOUNT:
		fields(d, FREQUENCY_CHOKE, 1);
		break;
	}
}

static void
user_info(decoder_t *d, unsigned op)
{
	d->state.cursor = d->state.length;
	fields(d, FREQUENCY_SLOT, 1);

	if (op == SVC_SETINFO) {
		qwz_decode_string(d, FREQUENCY_KEY);
		qwz_decode_string(d, FREQUENCY_VALUE);
	} else {
		qwz_decode_bytes(
			d, FREQUENCY_USERID, UPDATE_USERINFO_USERID_SIZE);
		qwz_decode_string(d, FREQUENCY_USERINFO);
	}

	qwz_identity(&d->state, op);
}

static void
text_service(decoder_t *d, unsigned op)
{
	unsigned mode;

	switch (op) {
	case SVC_PRINT:
		mode = qwz_decode_symbol(d, FREQUENCY_PRINT_MODE);
		qwz_write_byte(&d->state, mode);
		qwz_decode_string(d,
			mode == PRINT_CHAT ? FREQUENCY_CHAT : FREQUENCY_PRINT);
		break;

	case SVC_STUFFTEXT:
		qwz_decode_string(d, FREQUENCY_STUFF);
		break;

	case SVC_CENTERPRINT:
		qwz_decode_string(d, FREQUENCY_CENTER);
		break;

	case SVC_LIGHTSTYLE:
		fields(d, FREQUENCY_BYTE, 1);
		qwz_decode_string(d, FREQUENCY_BYTE);
		break;

	case SVC_QIZMOSTRING:
		qwz_decode_string(d, FREQUENCY_BYTE);
		break;

	case SVC_SERVERINFO:
		qwz_decode_string(d, FREQUENCY_SERVERINFO);
		qwz_decode_string(d, FREQUENCY_SERVERINFO);
		break;

	case SVC_SETINFO:
	case SVC_UPDATEUSERINFO:
		user_info(d, op);
		break;
	}
}

int
qwz_decode_operation(decoder_t *d, unsigned op)
{
	/* QWD needs the full opcode for the reconstructed entity list. */
	qwz_write_byte(&d->state,
		op == SVC_DELTAPACKETENTITIES ? SVC_PACKETENTITIES : op);

	switch (qwz_service_kind(op)) {
	case SERVICE_PLAYER:
		return qwz_decode_player_info_deltas(d);

	case SERVICE_ENTITIES:
		return qwz_decode_packet_entities(d);

	case SERVICE_EFFECT:
		qwz_decode_effect(d, op);
		break;

	case SERVICE_TEXT:
		text_service(d, op);
		break;

	case SERVICE_STATUS:
		status_service(d, op);
		break;

	case SERVICE_VOICE:
		fields(d, FREQUENCY_VOICE, SVC_QIZMOVOICE_PAYLOAD_SIZE);
		break;

	case SERVICE_LITERAL:
		qwz_decode_bytes(d, FREQUENCY_BYTE, qwz_literal_size(op));
		break;

	case SERVICE_RAW:
		qwz_fail(&d->state.codec, QWZ_ERR_COMPRESSED_OPCODE);
	}

	return 1;
}
