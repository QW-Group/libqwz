#include <string.h>

#include "binary.h"
#include "encoder.h"
#include "frequency.h"
#include "operations.h"
#include "qizmo.h"

static void
fields(encoder_t *e, unsigned row, unsigned count)
{
	while (count--) {
		qwz_encode_symbol(e, row++, qwz_read_byte(&e->state));
	}
}

static void
slot_delta(encoder_t *e, uint8_t *previous)
{
	uint8_t slot = qwz_read_byte(&e->state);

	qwz_encode_symbol(e, FREQUENCY_SLOT_DELTA, (uint8_t)(slot - *previous));
	*previous = slot;
}

static void
status_service(encoder_t *e, unsigned op)
{
	packet_t *p = &e->state.packet;

	switch (op) {
	case SVC_UPDATEPING:
		slot_delta(e, &p->last_ping);
		fields(e, FREQUENCY_PING, 2);
		break;

	case SVC_UPDATEPL:
		slot_delta(e, &p->last_loss);
		fields(e, FREQUENCY_LOSS, 1);
		break;

	case SVC_UPDATEFRAGS:
		fields(e, FREQUENCY_SLOT, 1);
		fields(e, FREQUENCY_FRAGS, 2);
		break;

	case SVC_UPDATESTAT:
		fields(e, FREQUENCY_STAT, 2);
		break;

	case SVC_UPDATESTATLONG:
		fields(e, FREQUENCY_STAT_LONG, 5);
		break;

	case SVC_CHOKECOUNT:
		fields(e, FREQUENCY_CHOKE, 1);
		break;
	}
}

static void
user_info(encoder_t *e, unsigned op)
{
	qwz_state_t *s = &e->state;

	fields(e, FREQUENCY_SLOT, 1);

	if (op == SVC_SETINFO) {
		qwz_encode_string(e, FREQUENCY_KEY, qwz_read_string(s));
		qwz_encode_string(e, FREQUENCY_VALUE, qwz_read_string(s));
	} else {
		qwz_encode_bytes(e, FREQUENCY_USERID,
			qwz_read_bytes(s, UPDATE_USERINFO_USERID_SIZE),
			UPDATE_USERINFO_USERID_SIZE);
		qwz_encode_string(e, FREQUENCY_USERINFO, qwz_read_string(s));
	}
}

static void
text_service(encoder_t *e, unsigned op)
{
	qwz_state_t *s = &e->state;
	unsigned mode;

	switch (op) {
	case SVC_PRINT:
		mode = qwz_read_byte(s);
		qwz_encode_symbol(e, FREQUENCY_PRINT_MODE, mode);
		qwz_encode_string(e,
			mode == PRINT_CHAT ? FREQUENCY_CHAT : FREQUENCY_PRINT,
			qwz_read_string(s));
		break;

	case SVC_STUFFTEXT:
		qwz_encode_string(e, FREQUENCY_STUFF, qwz_read_string(s));
		break;

	case SVC_CENTERPRINT:
		qwz_encode_string(e, FREQUENCY_CENTER, qwz_read_string(s));
		break;

	case SVC_LIGHTSTYLE:
		fields(e, FREQUENCY_BYTE, 1);
		qwz_encode_string(e, FREQUENCY_BYTE, qwz_read_string(s));
		break;

	case SVC_SERVERINFO:
		qwz_encode_string(e, FREQUENCY_SERVERINFO, qwz_read_string(s));
		qwz_encode_string(e, FREQUENCY_SERVERINFO, qwz_read_string(s));
		break;

	case SVC_SETINFO:
	case SVC_UPDATEUSERINFO:
		user_info(e, op);
		break;
	}
}

static void
encode_operation(encoder_t *e, unsigned op)
{
	int size;

	/* Qizmo uses the delta opcode even when the base is empty. */
	qwz_encode_symbol(e, FREQUENCY_OPCODE,
		op == SVC_PACKETENTITIES ? SVC_DELTAPACKETENTITIES : op);

	switch (qwz_service_kind(op)) {
	case SERVICE_ENTITIES:
		qwz_encode_packet_entities(e);
		break;

	case SERVICE_EFFECT:
		qwz_encode_effect(e, op);
		break;

	case SERVICE_TEXT:
		text_service(e, op);
		break;

	case SERVICE_STATUS:
		status_service(e, op);
		break;

	case SERVICE_VOICE:
		fields(e, FREQUENCY_VOICE, SVC_QIZMOVOICE_PAYLOAD_SIZE);
		break;

	case SERVICE_LITERAL:
		size = qwz_literal_size(op);
		qwz_encode_bytes(e, FREQUENCY_BYTE,
			qwz_read_bytes(&e->state, size), size);
		break;

	case SERVICE_PLAYER:
	case SERVICE_RAW:
		qwz_fail(&e->state.codec, QWZ_ERR_COMPRESSED_OPCODE);
	}
}

/* Count the NUL so an empty PRINT_HIGH still triggers a later flush. */
static void
append_print(encoder_t *e)
{
	text_t *t = &e->strings;
	const char *text;
	size_t length;
	size_t offset = t->length ? t->length - 1 : 0;

	qwz_read_byte(&e->state);
	text = qwz_read_string(&e->state);
	length = strlen(text) + 1;

	if (length > sizeof(t->text) - offset) {
		qwz_fail(&e->state.codec, QWZ_ERR_PACKET_SIZE);
	}

	memcpy(t->text + offset, text, length);
	t->length = offset + length;
}

static void
flush_print(encoder_t *e)
{
	if (!e->strings.length) {
		return;
	}

	qwz_encode_symbol(e, FREQUENCY_OPCODE, SVC_PRINT);
	qwz_encode_symbol(e, FREQUENCY_PRINT_MODE, PRINT_HIGH);
	qwz_encode_string(e, FREQUENCY_PRINT, e->strings.text);
	e->strings.length = 0;
}

static void
emit_group(encoder_t *e, unsigned start, unsigned end, int userinfo)
{
	qwz_state_t *s = &e->state;
	unsigned i;

	for (i = start; i < end; i++) {
		unsigned op;

		s->cursor = QWD_PACKET + e->services.offsets[i];
		op = qwz_read_byte(s);

		if ((op == SVC_UPDATEUSERINFO) != userinfo) {
			continue;
		}

		if (op == SVC_PRINT && s->record[s->cursor] == PRINT_HIGH) {
			append_print(e);
			continue;
		}

		flush_print(e);
		encode_operation(e, op);
	}
}

void
qwz_encode_operations(encoder_t *e)
{
	const services_t *list = &e->services;

	/* Qizmo defers user info before merging print fragments. Changing
	 * this order can split a single message into several records. */
	emit_group(e, list->held, list->count, 0);
	emit_group(e, list->held, list->count, 1);
	emit_group(e, 0, list->held, 1);
	emit_group(e, 0, list->held, 0);
	flush_print(e);
}
