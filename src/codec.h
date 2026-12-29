#ifndef QWZ_CODEC_H
#define QWZ_CODEC_H

#include <setjmp.h>
#include <stdint.h>

#include "qwz.h"

/* Manual builds use the same default as CMake. */
#ifndef QWZ_OUTPUT_LIMIT_MIB
#define QWZ_OUTPUT_LIMIT_MIB 256
#endif

#if QWZ_OUTPUT_LIMIT_MIB < 1 || QWZ_OUTPUT_LIMIT_MIB > SIZE_MAX / 1048576
#error "QWZ_OUTPUT_LIMIT_MIB must fit in size_t after conversion to bytes"
#endif

#define QWZ_OUTPUT_LIMIT ((size_t)QWZ_OUTPUT_LIMIT_MIB * 1024 * 1024)

typedef struct {
	jmp_buf abort;
	int error;
	int discard_output;

	/* Keep partial output here so a failed read or write can release it
	 * after longjmp, even if a nested call moved the allocation. */
	qwz_buffer_t output;
	size_t capacity;
} qwz_codec_t;

int qwz_verify(const qwz_buffer_t *input);
void qwz_fail(qwz_codec_t *codec, int status);
void qwz_append(qwz_codec_t *codec, const void *data, size_t size);
int qwz_finish_output(qwz_codec_t *codec, qwz_buffer_t *output);

#endif
