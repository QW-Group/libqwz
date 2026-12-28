#ifndef QWZ_ENCODER_H
#define QWZ_ENCODER_H

#include "range.h"
#include "state.h"

typedef struct {
	/* Each opcode needs a byte, so PACKET_SIZE bounds the offset count. */
	uint16_t offsets[PACKET_SIZE];
	unsigned count;
	unsigned held;
	unsigned primary;
} services_t;

typedef struct {
	/* Leave room for the string terminator and the empty suffix cost. */
	char text[PACKET_SIZE + 1];
	size_t length;
	double cost[PACKET_SIZE + 1];
	uint16_t choice[PACKET_SIZE];
} text_t;

typedef struct {
	qwz_state_t state;

	range_t range;
	uint32_t previous_low;
	int cache;
	size_t pending;

	const uint8_t *input;
	size_t remaining;

	int timestamp_started;
	int after_demo_set;
	int disconnected;
	int reliable_ack;

	services_t services;
	text_t strings;
} encoder_t;

void qwz_start_encoder(encoder_t *e);
void qwz_finish_encoder(encoder_t *e);

void qwz_encode_record_type(encoder_t *e, unsigned type);
void qwz_encode_symbol(encoder_t *e, unsigned row, unsigned value);
void qwz_encode_pair(encoder_t *e, unsigned row, uint16_t value);
void qwz_encode_bytes(
	encoder_t *e, unsigned row, const uint8_t *p, size_t size);

uint16_t qwz_pack_delta(uint16_t word);
unsigned qwz_delta_mask(uint16_t packed);
void qwz_encode_delta(encoder_t *e, unsigned row, uint16_t packed);

void qwz_encode_packet(encoder_t *e, const uint8_t *data, size_t size);
void qwz_encode_operations(encoder_t *e);
void qwz_encode_effect(encoder_t *e, unsigned op);
void qwz_encode_string(encoder_t *e, unsigned row, const char *data);
void qwz_encode_players(encoder_t *e);
void qwz_encode_packet_entities(encoder_t *e);

#endif
