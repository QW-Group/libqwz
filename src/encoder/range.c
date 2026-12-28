#include "encoder.h"
#include "frequency.h"

void
qwz_start_encoder(encoder_t *e)
{
	qwz_init_range(&e->range);
	e->cache = -1;
}

static void
emit_byte(encoder_t *e, uint8_t value)
{
	qwz_append(&e->state.codec, &value, 1);
}

static void
flush_cache(encoder_t *e)
{
	int carry = e->range.low < e->previous_low;

	if (e->cache >= 0) {
		emit_byte(e, e->cache + carry);
	}

	while (e->pending) {
		emit_byte(e, carry ? 0 : UINT8_MAX);
		e->pending--;
	}
}

/* While the interval wraps, a later carry can still change the cached
 * byte and every pending byte that follows it. */
static void
renormalize(encoder_t *e)
{
	range_t *range = &e->range;

	if (range->low <= range->high) {
		flush_cache(e);
		e->cache = range->low >> 24;
	} else {
		e->pending++;
	}

	qwz_shift_range(range);
	e->previous_low = range->low;
}

void
qwz_finish_encoder(encoder_t *e)
{
	const range_t *range = &e->range;

	/* After a final carry the pending bytes would all be zero, so the
	 * decoder's zero padding already supplies them. */
	if (range->low > range->high) {
		emit_byte(e, e->cache + 1);
		return;
	}

	flush_cache(e);

	if (range->low) {
		emit_byte(e, range->high >> 24);
	}
}

static void
encode_model_symbol(encoder_t *e, qwz_model_t model, unsigned symbol)
{
	range_t *range = &e->range;

	qwz_narrow_range(&e->state.codec, range, model, symbol);

	while (range->high - range->low <= RENORMALIZE_THRESHOLD) {
		renormalize(e);
	}
}

void
qwz_encode_record_type(encoder_t *e, unsigned type)
{
	encode_model_symbol(e, qwz_record_model, type);
}

void
qwz_encode_symbol(encoder_t *e, unsigned row, unsigned value)
{
	encode_model_symbol(e, qwz_model(row), value);
}

void
qwz_encode_pair(encoder_t *e, unsigned row, uint16_t value)
{
	qwz_encode_symbol(e, row, (uint8_t)value);
	qwz_encode_symbol(e, row + 1, value >> 8);
}

void
qwz_encode_bytes(encoder_t *e, unsigned row, const uint8_t *p, size_t size)
{
	qwz_model_t model = qwz_model(row);

	while (size--) {
		encode_model_symbol(e, model, *p++);
	}
}

/* Compensate for the decoder sign-extending a negative low byte. */
uint16_t
qwz_pack_delta(uint16_t word)
{
	return word + ((word & 128) << 1);
}

unsigned
qwz_delta_mask(uint16_t packed)
{
	return ((packed & UINT8_MAX) != 0) | ((packed > UINT8_MAX) << 1);
}

void
qwz_encode_delta(encoder_t *e, unsigned row, uint16_t packed)
{
	if (packed & UINT8_MAX) {
		qwz_encode_symbol(e, row, (uint8_t)packed);
	}

	if (packed >> 8) {
		qwz_encode_symbol(e, row + 1, packed >> 8);
	}
}
