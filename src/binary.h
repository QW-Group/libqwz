#ifndef QWZ_BINARY_H
#define QWZ_BINARY_H

#include "state.h"

uint32_t qwz_load_u32(const uint8_t *p);
void qwz_store_u32(uint8_t *p, uint32_t value);

const uint8_t *qwz_read_bytes(qwz_state_t *state, size_t length);
uint8_t qwz_read_byte(qwz_state_t *state);
uint16_t qwz_read_word(qwz_state_t *state);
const char *qwz_read_string(qwz_state_t *state);
void qwz_read_vector(qwz_state_t *state, uint16_t vector[3]);

void qwz_write_byte(qwz_state_t *state, unsigned value);
void qwz_write_word(qwz_state_t *state, unsigned value);
void qwz_write_float(qwz_state_t *state, float value);
void qwz_write_vector(qwz_state_t *state, const uint16_t vector[3]);

#endif
