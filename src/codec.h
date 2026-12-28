#ifndef QWZ_CODEC_H
#define QWZ_CODEC_H

#include <setjmp.h>

#include "qwz.h"

typedef struct {
	jmp_buf abort;
	int error;

	/* Keep partial output here so a failed read or write can release it
	 * after longjmp, even if a nested call moved the allocation. */
	qwz_buffer_t output;
	size_t capacity;
} qwz_codec_t;

void qwz_fail(qwz_codec_t *codec, int status);
void qwz_append(qwz_codec_t *codec, const void *data, size_t size);
int qwz_finish_output(qwz_codec_t *codec, qwz_buffer_t *output);

#endif
