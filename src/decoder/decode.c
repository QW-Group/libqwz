#include <stdlib.h>
#include <string.h>

#include "binary.h"
#include "decoder.h"
#include "frequency.h"
#include "qizmo.h"

static uint16_t
decode_word_delta(decoder_t *d, uint16_t mask, int index)
{
	return qwz_decode_delta(
		d, FREQUENCY_CMD_WORD + 2 * index, mask >> (2 * index));
}

static void
update_command(decoder_t *d)
{
	command_t *cmd = &d->state.command;
	int i;

	cmd->mask &= QIZMO_CM_PREDICTION_MASK;
	cmd->mask ^= qwz_decode_pair(d, FREQUENCY_CMD_MASK);

	for (i = 0; i < 3; i++) {
		cmd->angle_deltas[i] += decode_word_delta(d, cmd->mask, i);
		cmd->angles[i] += cmd->angle_deltas[i];
	}

	for (i = 0; i < 3; i++) {
		cmd->movement[i] += decode_word_delta(d, cmd->mask, i + 3);
	}

	if (cmd->mask & QIZMO_CM_BUTTONS) {
		cmd->buttons ^= qwz_decode_symbol(d, FREQUENCY_CMD_BUTTONS);
	}

	if (cmd->mask & QIZMO_CM_MSEC) {
		cmd->msec += qwz_decode_symbol(d, FREQUENCY_CMD_MSEC);
	}

	if (cmd->mask & QIZMO_CM_IMPULSE) {
		cmd->impulse = qwz_decode_symbol(d, FREQUENCY_CMD_IMPULSE);
	}
}

static void
write_command(qwz_state_t *state)
{
	const command_t *cmd = &state->command;
	int i;

	/* QWD readers expect zero padding and a second copy of the angles. */
	qwz_store_u32(state->record + QWD_HEADER, cmd->msec);
	state->length = QWD_HEADER + CMD_ANGLE_OFFSET;

	for (i = 0; i < 3; i++) {
		qwz_write_float(
			state, (int16_t)cmd->angles[i] * DEGREES_PER_UNIT);
	}

	qwz_write_vector(state, cmd->movement);
	qwz_write_byte(state, cmd->buttons);
	qwz_write_byte(state, cmd->impulse);

	memcpy(state->record + state->length,
		state->record + QWD_HEADER + CMD_ANGLE_OFFSET, CMD_ANGLE_SIZE);
	state->length += CMD_ANGLE_SIZE;
}

static void
decode_demo_cmd(decoder_t *d)
{
	qwz_state_t *state = &d->state;

	update_command(d);
	write_command(state);
	qwz_commit_command_scale(state);

	state->timestamp_delta += qwz_decode_symbol(d, FREQUENCY_TIME);
	state->timestamp_millis += state->timestamp_delta;
}

static void
decode_demo_set(decoder_t *d)
{
	qwz_state_t *state = &d->state;

	qwz_decode_bytes(d, FREQUENCY_BYTE, QWD_SET_PAYLOAD_SIZE);
	state->command_sequence = qwz_load_u32(state->record + QWD_HEADER);
	qwz_rebuild_remaps(state);
}

static int
decode_record(decoder_t *d, unsigned command)
{
	qwz_state_t *state = &d->state;
	float timestamp = (float)((double)state->timestamp_millis /
		MILLISECONDS_PER_SECOND);

	state->length = 0;
	qwz_write_float(state, timestamp);
	qwz_write_byte(state, command);

	switch (command) {
	case DEM_CMD:
		decode_demo_cmd(d);
		break;

	case DEM_READ:
		return qwz_decode_packet(d);

	case DEM_SET:
		decode_demo_set(d);
		break;
	}

	return 0;
}

static void
decode_records(decoder_t *d)
{
	qwz_state_t *state = &d->state;
	int finished;
	unsigned command;

	qwz_init_state(state);

	do {
		command = qwz_decode_record_type(d);
		if (command == DEM_END) {
			return;
		}

		/* A DEM_READ that ends playback still belongs in the QWD. */
		finished = decode_record(d, command);
		qwz_append(&state->codec, state->record, state->length);
	} while (!finished);
}

static int
decode(const void *input, size_t size, qwz_buffer_t *output)
{
	decoder_t *d;
	qwz_codec_t *codec;
	int status;

	if (!input) {
		return QWZ_ERR_ARGUMENT;
	}

	if (!size) {
		return QWZ_ERR_TRUNCATED;
	}

	d = calloc(1, sizeof(*d));
	if (!d) {
		return QWZ_ERR_MEMORY;
	}

	codec = &d->state.codec;
	codec->discard_output = output == NULL;

	if (setjmp(codec->abort) == 0) {
		qwz_start_decoder(d, input, size);
		decode_records(d);
	}

	status = qwz_finish_output(codec, output);
	free(d);

	return status;
}

/* The same build must be able to decode any QWZ it produces.
 *
 * The output limit applies to the QWZ when encoding and to the QWD when
 * decoding. For example, a 314,072,889-byte recording compressed to
 * 13,505,468 bytes. The default 256 MiB limit allowed the encoder to
 * write the QWZ but prevented the decoder from restoring the full QWD.
 *
 * Even if the original QWD fits, the reconstructed QWD can be larger.
 * For each secondary player in a compressed packet, the decoder sets
 * PF_MSEC and writes a timing byte. Each player update that originally
 * omitted this field adds an extra byte to the decoded QWD.
 *
 * A full decode checks the actual packet and demo sizes. During
 * verification, the decoder keeps a running total of decoded bytes
 * without allocating a buffer for the entire QWD. */
int
qwz_verify(const qwz_buffer_t *input)
{
	return decode(input->data, input->size, NULL);
}

int
qwz_decode(const void *input, size_t size, qwz_buffer_t *output)
{
	if (!output) {
		return QWZ_ERR_ARGUMENT;
	}

	output->data = NULL;
	output->size = 0;

	return decode(input, size, output);
}
