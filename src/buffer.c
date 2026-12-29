#include <stdlib.h>
#include <string.h>

#include "codec.h"

void
qwz_free(qwz_buffer_t *buffer)
{
	if (!buffer) {
		return;
	}

	free(buffer->data);
	buffer->data = NULL;
	buffer->size = 0;
}

static void
reserve(qwz_codec_t *codec, size_t required)
{
	size_t capacity = codec->capacity;
	const size_t limit = QWZ_OUTPUT_LIMIT;
	unsigned char *data;

	if (required <= capacity) {
		return;
	}

	if (!capacity) {
		capacity = 4096;
	}

	/* Check before doubling to avoid overflow and respect limits that
	 * fall between growth steps. */
	while (capacity < required) {
		capacity = capacity > limit / 2 ? limit : capacity * 2;
	}

	data = realloc(codec->output.data, capacity);
	if (!data) {
		qwz_fail(codec, QWZ_ERR_MEMORY);
	}

	codec->output.data = data;
	codec->capacity = capacity;
}

void
qwz_append(qwz_codec_t *codec, const void *data, size_t size)
{
	qwz_buffer_t *out = &codec->output;

	if (!size) {
		return;
	}

	if (size > QWZ_OUTPUT_LIMIT - out->size) {
		qwz_fail(codec, QWZ_ERR_OUTPUT_LIMIT);
	}

	if (!codec->discard_output) {
		reserve(codec, out->size + size);
		memcpy(out->data + out->size, data, size);
	}

	out->size += size;
}

int
qwz_finish_output(qwz_codec_t *codec, qwz_buffer_t *output)
{
	if (codec->error || !output) {
		qwz_free(&codec->output);
		return codec->error;
	}

	*output = codec->output;
	return QWZ_OK;
}
