#include "range.h"

void
qwz_init_range(range_t *range)
{
	range->low = 0;
	range->high = UINT32_MAX;
}

/* An interval can cross zero, so the width must wrap at 32 bits
 * before it is widened for the frequency products. */
void
qwz_narrow_range(
	qwz_codec_t *codec, range_t *range, qwz_model_t model, unsigned symbol)
{
	uint64_t width = range->high - range->low;
	uint32_t lower = 0;
	uint32_t upper;

	if (symbol >= model.count) {
		qwz_fail(codec, QWZ_ERR_INTERVAL);
	}

	if (symbol) {
		lower = (model.cumulative[symbol - 1] * width) >> 32;
	}

	upper = (model.cumulative[symbol] * width) >> 32;
	if (upper <= lower) {
		qwz_fail(codec, QWZ_ERR_INTERVAL);
	}

	range->high = range->low + upper - 1;
	range->low += lower;
}

void
qwz_shift_range(range_t *range)
{
	range->high = (range->high << 8) | UINT8_MAX;
	range->low <<= 8;
}
