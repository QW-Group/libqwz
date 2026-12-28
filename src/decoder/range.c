#include "binary.h"
#include "decoder.h"
#include "frequency.h"

#define INITIAL_CODE_SIZE 4

/* Qizmo can omit the tail of the final interval. Pad just the four-byte
 * lookahead so a truncated stream cannot keep decoding zeros forever. */
static unsigned
next_byte(decoder_t *d)
{
	if (d->remaining) {
		d->remaining--;
		return *d->input++;
	}

	if (d->padding >= INITIAL_CODE_SIZE) {
		qwz_fail(&d->state.codec, QWZ_ERR_TRUNCATED);
	}

	d->padding++;
	return 0;
}

void
qwz_start_decoder(decoder_t *d, const void *input, size_t size)
{
	int i;

	d->input = input;
	d->remaining = size;
	qwz_init_range(&d->range);

	for (i = 0; i < INITIAL_CODE_SIZE; i++) {
		d->code = (d->code << 8) | next_byte(d);
	}
}

/* Halving the step works because every alphabet size is a power of two. */
static unsigned
find_symbol(qwz_model_t model, uint32_t scaled)
{
	unsigned step;
	unsigned symbol = 0;

	for (step = model.count / 2; step; step >>= 1) {
		if (model.cumulative[symbol + step - 1] <= scaled) {
			symbol += step;
		}
	}

	return symbol;
}

static unsigned
decode_model_symbol(decoder_t *d, qwz_model_t model)
{
	range_t *range = &d->range;
	uint32_t width;
	uint32_t scaled;
	uint64_t offset;
	unsigned symbol;

	while (range->high - range->low <= RENORMALIZE_THRESHOLD) {
		qwz_shift_range(range);
		d->code = (d->code << 8) | next_byte(d);
	}

	width = range->high - range->low;
	offset = (uint64_t)(d->code - range->low) << 32;
	scaled = (uint32_t)((offset | UINT32_MAX) / width);
	symbol = find_symbol(model, scaled);

	qwz_narrow_range(&d->state.codec, range, model, symbol);
	return symbol;
}

unsigned
qwz_decode_record_type(decoder_t *d)
{
	return decode_model_symbol(d, qwz_record_model);
}

unsigned
qwz_decode_symbol(decoder_t *d, unsigned row)
{
	return decode_model_symbol(d, qwz_model(row));
}

uint16_t
qwz_decode_pair(decoder_t *d, unsigned row)
{
	uint16_t low = qwz_decode_symbol(d, row);

	return low | qwz_decode_symbol(d, row + 1) << 8;
}

void
qwz_decode_bytes(decoder_t *d, unsigned row, size_t size)
{
	qwz_model_t model = qwz_model(row);

	while (size--) {
		qwz_write_byte(&d->state, decode_model_symbol(d, model));
	}
}

/* A negative low byte lets small negative deltas omit the high byte. */
uint16_t
qwz_decode_delta(decoder_t *d, unsigned row, unsigned mask)
{
	uint16_t value = 0;

	if (mask & 1) {
		value = (int8_t)qwz_decode_symbol(d, row);
	}

	if (mask & 2) {
		value += qwz_decode_symbol(d, row + 1) << 8;
	}

	return value;
}
