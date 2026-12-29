#include <stdlib.h>
#include <string.h>

#include "binary.h"
#include "encoder.h"
#include "frequency.h"
#include "qizmo.h"

static const uint8_t *
take_input(encoder_t *e, size_t count)
{
	const uint8_t *p = e->input;

	if (count > e->remaining) {
		qwz_fail(&e->state.codec, QWZ_ERR_SHORT_QWD);
	}

	e->remaining -= count;
	e->input += count;

	return p;
}

static float
read_float(const uint8_t *data)
{
	uint32_t bits = qwz_load_u32(data);
	float value;

	memcpy(&value, &bits, sizeof(value));
	return value;
}

static uint32_t
timestamp_milliseconds(encoder_t *e, const uint8_t *data)
{
	double scaled =
		(double)read_float(data) * MILLISECONDS_PER_SECOND + 0.5;
	const double limit = -(double)INT64_MIN;

	if (!(scaled >= -limit && scaled < limit)) {
		qwz_fail(&e->state.codec, QWZ_ERR_TIMESTAMP);
	}

	return (uint32_t)(int64_t)scaled;
}

static void
encode_timestamp(encoder_t *e, uint32_t timestamp)
{
	qwz_state_t *s = &e->state;
	uint32_t advance;

	if (!e->timestamp_started) {
		s->timestamp_millis = timestamp;
		e->timestamp_started = 1;
	}

	advance = timestamp - s->timestamp_millis;
	if (advance > UINT8_MAX) {
		advance = UINT8_MAX;
	}

	qwz_encode_symbol(
		e, FREQUENCY_TIME, (uint8_t)(advance - s->timestamp_delta));
	s->timestamp_delta = advance;
	s->timestamp_millis = timestamp;
}

static uint16_t
packed_angle(encoder_t *e, const uint8_t *data)
{
	float degrees = read_float(data);
	int units;
	float restored;
	uint32_t bits;

	if (!(degrees >= -DEGREES_PER_TURN / 2 &&
		    degrees < DEGREES_PER_TURN / 2)) {
		qwz_fail(&e->state.codec, QWZ_ERR_USERCMD);
	}

	units = (int)((double)degrees * UNITS_PER_TURN / DEGREES_PER_TURN);
	restored = units * DEGREES_PER_UNIT;
	memcpy(&bits, &restored, sizeof(bits));

	if (bits != qwz_load_u32(data)) {
		qwz_fail(&e->state.codec, QWZ_ERR_USERCMD);
	}

	return (uint16_t)units;
}

static void
read_command(encoder_t *e, command_t *cmd)
{
	const command_t *previous = &e->state.command;
	const uint8_t *payload = take_input(e, CMD_PAYLOAD_SIZE);
	const uint8_t *angles = payload + CMD_ANGLE_OFFSET;
	const uint8_t *movement = payload + CMD_MOVEMENT_OFFSET;
	int i;

	if (payload[1] || payload[2] || payload[3]) {
		qwz_fail(&e->state.codec, QWZ_ERR_USERCMD);
	}

	if (memcmp(angles, payload + CMD_ANGLE_COPY_OFFSET, CMD_ANGLE_SIZE)) {
		qwz_fail(&e->state.codec, QWZ_ERR_USERCMD);
	}

	cmd->msec = payload[0];
	cmd->buttons = payload[CMD_BUTTONS_OFFSET];
	cmd->impulse = payload[CMD_IMPULSE_OFFSET];

	if (!cmd->impulse && previous->impulse) {
		qwz_fail(&e->state.codec, QWZ_ERR_IMPULSE);
	}

	for (i = 0; i < 3; i++) {
		cmd->angles[i] = packed_angle(e, angles + 4 * i);
		cmd->angle_deltas[i] = cmd->angles[i] - previous->angles[i];
		cmd->movement[i] = movement[2 * i] | movement[2 * i + 1] << 8;
	}
}

static uint16_t
command_mask(
	const command_t *cmd, const command_t *previous, uint16_t changes[6])
{
	uint16_t mask = 0;
	int i;

	/* The mask must follow QWD order even though the predictor tracks
	 * angle deltas separately from movement. */
	for (i = 0; i < 3; i++) {
		changes[i] = qwz_pack_delta(
			cmd->angle_deltas[i] - previous->angle_deltas[i]);
		changes[i + 3] = qwz_pack_delta(
			cmd->movement[i] - previous->movement[i]);
	}

	for (i = 0; i < 6; i++) {
		mask |= qwz_delta_mask(changes[i]) << (2 * i);
	}

	if (cmd->buttons != previous->buttons) {
		mask |= QIZMO_CM_BUTTONS;
	}

	if (cmd->msec != previous->msec) {
		mask |= QIZMO_CM_MSEC;
	}

	/* Suppressing an unchanged impulse would change Qizmo's byte stream. */
	if (cmd->impulse) {
		mask |= QIZMO_CM_IMPULSE;
	}

	return mask;
}

static void
encode_demo_cmd(encoder_t *e)
{
	const command_t *previous = &e->state.command;
	command_t cmd = {0};
	uint16_t changes[6];
	uint16_t mask_delta;
	int i;

	read_command(e, &cmd);
	cmd.mask = command_mask(&cmd, previous, changes);
	mask_delta = cmd.mask ^ (previous->mask & QIZMO_CM_PREDICTION_MASK);

	qwz_encode_pair(e, FREQUENCY_CMD_MASK, mask_delta);

	for (i = 0; i < 6; i++) {
		qwz_encode_delta(e, FREQUENCY_CMD_WORD + 2 * i, changes[i]);
	}

	if (cmd.mask & QIZMO_CM_BUTTONS) {
		qwz_encode_symbol(e, FREQUENCY_CMD_BUTTONS,
			cmd.buttons ^ previous->buttons);
	}

	if (cmd.mask & QIZMO_CM_MSEC) {
		qwz_encode_symbol(e, FREQUENCY_CMD_MSEC,
			(uint8_t)(cmd.msec - previous->msec));
	}

	if (cmd.mask & QIZMO_CM_IMPULSE) {
		qwz_encode_symbol(e, FREQUENCY_CMD_IMPULSE, cmd.impulse);
	}

	e->state.command = cmd;
	qwz_commit_command_scale(&e->state);
}

static void
encode_demo_read(encoder_t *e)
{
	uint32_t size = qwz_load_u32(take_input(e, QWD_READ_SIZE_FIELD_SIZE));

	if (!size) {
		qwz_fail(&e->state.codec, QWZ_ERR_EMPTY_PACKET);
	}

	if (size > PACKET_SIZE) {
		qwz_fail(&e->state.codec, QWZ_ERR_PACKET_SIZE);
	}

	qwz_encode_packet(e, take_input(e, size), size);
	e->after_demo_set = 0;
}

static void
encode_demo_set(encoder_t *e)
{
	const uint8_t *data = take_input(e, QWD_SET_PAYLOAD_SIZE);

	qwz_encode_bytes(e, FREQUENCY_BYTE, data, QWD_SET_PAYLOAD_SIZE);
	e->state.command_sequence = qwz_load_u32(data);
	qwz_rebuild_remaps(&e->state);
	e->after_demo_set = 1;
}

static void
encode_records(encoder_t *e)
{
	unsigned previous_command = DEM_END;

	while (e->remaining) {
		const uint8_t *header = take_input(e, QWD_HEADER);
		uint32_t timestamp = timestamp_milliseconds(e, header);
		unsigned command = header[QWD_TIMESTAMP_SIZE];

		if (previous_command == DEM_CMD) {
			encode_timestamp(e, timestamp);
		}

		if (command > DEM_SET) {
			qwz_fail(&e->state.codec, QWZ_ERR_RECORD);
		}

		qwz_encode_record_type(e, command);

		switch (command) {
		case DEM_CMD:
			encode_demo_cmd(e);
			break;

		case DEM_READ:
			encode_demo_read(e);
			break;

		case DEM_SET:
			encode_demo_set(e);
			break;
		}

		previous_command = command;
	}

	/* The decoder expects a time symbol after every command, including
	 * the last one. No later record can observe this timestamp. */
	if (previous_command == DEM_CMD) {
		qwz_encode_symbol(e, FREQUENCY_TIME, 0);
	}

	qwz_encode_record_type(e, DEM_END);
}

int
qwz_encode(const void *input, size_t size, qwz_buffer_t *output)
{
	encoder_t *e;
	qwz_codec_t *codec;
	int status;

	if (!output) {
		return QWZ_ERR_ARGUMENT;
	}

	output->data = NULL;
	output->size = 0;

	if (!input && size) {
		return QWZ_ERR_ARGUMENT;
	}

	if (size > QWZ_OUTPUT_LIMIT) {
		return QWZ_ERR_OUTPUT_LIMIT;
	}

	e = calloc(1, sizeof(*e));
	if (!e) {
		return QWZ_ERR_MEMORY;
	}

	e->input = input;
	e->remaining = size;

	codec = &e->state.codec;
	if (setjmp(codec->abort) == 0) {
		qwz_init_state(&e->state);
		qwz_start_encoder(e);
		encode_records(e);
		qwz_finish_encoder(e);
		codec->error = qwz_verify(&codec->output);
	}

	status = qwz_finish_output(codec, output);
	free(e);

	return status;
}
