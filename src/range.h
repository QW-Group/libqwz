#ifndef QWZ_RANGE_H
#define QWZ_RANGE_H

#include <stdint.h>

#include "codec.h"
#include "frequency.h"

#define RENORMALIZE_THRESHOLD (UINT32_MAX >> 8)

typedef struct {
	uint32_t low;
	uint32_t high;
} range_t;

void qwz_init_range(range_t *range);
void qwz_narrow_range(
	qwz_codec_t *codec, range_t *range, qwz_model_t model, unsigned symbol);
void qwz_shift_range(range_t *range);

#endif
