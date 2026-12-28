#include "binary.h"
#include "decoder.h"
#include "frequency.h"
#include "protocol/parser.h"
#include "qizmo.h"

typedef enum {
	PACKET_OK,
	PACKET_DROP,
	PACKET_END
} packet_result_t;

static void
decode_raw_packet(decoder_t *d)
{
	unsigned size = qwz_decode_symbol(d, FREQUENCY_BYTE);
	uint32_t seq;

	size |= qwz_decode_symbol(d, FREQUENCY_BYTE) << 8;
	qwz_decode_bytes(d, FREQUENCY_BYTE, size);

	if (size < QW_SERVER_PACKET_HEADER_SIZE) {
		return;
	}

	seq = qwz_load_u32(d->state.record + QWD_PACKET);

	/* Connectionless messages have no sequence to use for prediction. */
	if (seq == QW_CONNECTIONLESS_SEQUENCE) {
		return;
	}

	d->state.sequence = seq;
	qwz_raw_packet(&d->state);
	qwz_commit_packet(&d->state, 1);
}

static packet_result_t
decode_compressed_packet(decoder_t *d, unsigned mode)
{
	unsigned op;

	d->state.sequence = (d->state.sequence + mode) & QW_SEQUENCE_MASK;
	qwz_store_u32(d->state.record + QWD_PACKET, d->state.sequence);
	qwz_store_u32(d->state.record + QWD_PACKET + QW_PACKET_ACK_OFFSET,
		d->state.sequence);
	d->state.length = QWD_BODY;

	if (!qwz_decode_primary_player(d)) {
		return PACKET_DROP;
	}

	/* Qizmo uses a gap with only the primary player as an end marker. */
	op = qwz_decode_symbol(d, FREQUENCY_OPCODE);

	if (mode > 1 && op == SVC_BAD) {
		return PACKET_END;
	}

	while (op != SVC_BAD) {
		if (!qwz_decode_operation(d, op)) {
			return PACKET_DROP;
		}

		op = qwz_decode_symbol(d, FREQUENCY_OPCODE);
	}

	qwz_commit_packet(&d->state, 0);
	return PACKET_OK;
}

int
qwz_decode_packet(decoder_t *d)
{
	unsigned mode = qwz_decode_symbol(d, FREQUENCY_MODE);
	packet_result_t result = PACKET_OK;

	qwz_begin_packet(&d->state);
	d->state.length = QWD_PACKET;

	if (mode != RAW_PACKET_MODE) {
		result = decode_compressed_packet(d, mode);
	} else {
		decode_raw_packet(d);
	}

	/* Qizmo keeps the timestamp of a dropped packet or final sentinel.
	 * Discard any partial payload but keep the DEM_READ record. */
	if (result != PACKET_OK) {
		d->state.length = QWD_PACKET;
	}

	qwz_store_u32(d->state.record + QWD_HEADER,
		(uint32_t)d->state.length - QWD_PACKET);

	return result == PACKET_END;
}
