#include <string.h>

#include "binary.h"

uint32_t
qwz_load_u32(const uint8_t *p)
{
	return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

void
qwz_store_u32(uint8_t *p, uint32_t value)
{
	int i;

	for (i = 0; i < 4; i++) {
		p[i] = (uint8_t)(value >> (8 * i));
	}
}

const uint8_t *
qwz_read_bytes(qwz_state_t *state, size_t length)
{
	const uint8_t *p = state->record + state->cursor;

	if (length > state->length - state->cursor) {
		qwz_fail(&state->codec, QWZ_ERR_SHORT_PACKET);
	}

	state->cursor += length;

	return p;
}

uint8_t
qwz_read_byte(qwz_state_t *state)
{
	return *qwz_read_bytes(state, 1);
}

uint16_t
qwz_read_word(qwz_state_t *state)
{
	const uint8_t *p = qwz_read_bytes(state, 2);

	return p[0] | p[1] << 8;
}

const char *
qwz_read_string(qwz_state_t *state)
{
	const uint8_t *p = state->record + state->cursor;
	const uint8_t *end = memchr(p, 0, state->length - state->cursor);

	if (!end) {
		qwz_fail(&state->codec, QWZ_ERR_STRING);
	}

	state->cursor += (size_t)(end - p) + 1;
	return (const char *)p;
}

void
qwz_read_vector(qwz_state_t *state, uint16_t vector[3])
{
	int i;

	for (i = 0; i < 3; i++) {
		vector[i] = qwz_read_word(state);
	}
}

void
qwz_write_byte(qwz_state_t *state, unsigned value)
{
	if (state->length >= sizeof(state->record)) {
		qwz_fail(&state->codec, QWZ_ERR_PACKET_SIZE);
	}

	state->record[state->length++] = (uint8_t)value;
}

void
qwz_write_word(qwz_state_t *state, unsigned value)
{
	qwz_write_byte(state, value);
	qwz_write_byte(state, value >> 8);
}

void
qwz_write_float(qwz_state_t *state, float value)
{
	uint32_t bits;

	memcpy(&bits, &value, sizeof(bits));

	if (sizeof(state->record) - state->length < 4) {
		qwz_fail(&state->codec, QWZ_ERR_PACKET_SIZE);
	}

	qwz_store_u32(state->record + state->length, bits);
	state->length += 4;
}

void
qwz_write_vector(qwz_state_t *state, const uint16_t vector[3])
{
	int i;

	for (i = 0; i < 3; i++) {
		qwz_write_word(state, vector[i]);
	}
}
