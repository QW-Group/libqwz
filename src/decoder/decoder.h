#ifndef QWZ_DECODER_H
#define QWZ_DECODER_H

#include "range.h"
#include "state.h"

typedef struct {
	qwz_state_t state;

	range_t range;
	uint32_t code;

	const uint8_t *input;
	size_t remaining;
	unsigned padding;
} decoder_t;

void qwz_start_decoder(decoder_t *d, const void *input, size_t size);

unsigned qwz_decode_record_type(decoder_t *d);
unsigned qwz_decode_symbol(decoder_t *d, unsigned row);
uint16_t qwz_decode_pair(decoder_t *d, unsigned row);
void qwz_decode_bytes(decoder_t *d, unsigned row, size_t size);

uint16_t qwz_decode_delta(decoder_t *d, unsigned row, unsigned mask);

int qwz_decode_packet(decoder_t *d);
int qwz_decode_operation(decoder_t *d, unsigned op);
void qwz_decode_effect(decoder_t *d, unsigned op);
void qwz_decode_string(decoder_t *d, unsigned row);
int qwz_decode_primary_player(decoder_t *d);
int qwz_decode_player_info_deltas(decoder_t *d);
int qwz_decode_packet_entities(decoder_t *d);

#endif
