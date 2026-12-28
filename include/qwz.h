#ifndef LIBQWZ_H
#define LIBQWZ_H

#include <stddef.h>

typedef struct {
	unsigned char *data;
	size_t size;
} qwz_buffer_t;

#define QWZ_OK                    0
#define QWZ_ERR_ARGUMENT          1
#define QWZ_ERR_MEMORY            2
#define QWZ_ERR_OUTPUT_LIMIT      3
#define QWZ_ERR_TRUNCATED         4
#define QWZ_ERR_INTERVAL          5
#define QWZ_ERR_PROTOCOL          6
#define QWZ_ERR_RAW_OPCODE        7
#define QWZ_ERR_COMPRESSED_OPCODE 8
#define QWZ_ERR_SHORT_PACKET      9
#define QWZ_ERR_PACKET_SIZE       10
#define QWZ_ERR_STRING            11
#define QWZ_ERR_PLAYER_NAME       12
#define QWZ_ERR_PRECACHE          13
#define QWZ_ERR_PLAYER_COUNT      14
#define QWZ_ERR_ENTITY_COUNT      15
#define QWZ_ERR_BASELINE          16
#define QWZ_ERR_ENTITY_INDEX      17
#define QWZ_ERR_DUPLICATE_ENTITY  18
#define QWZ_ERR_SHORT_QWD         19
#define QWZ_ERR_TIMESTAMP         20
#define QWZ_ERR_RECORD            21
#define QWZ_ERR_USERCMD           22
#define QWZ_ERR_IMPULSE           23
#define QWZ_ERR_EMPTY_PACKET      24

/* Both calls borrow input and return an owned buffer on success.
 * Release the previous result before reusing output. Errors leave it empty.
 * Exceeding the limit (default 256 MiB) returns QWZ_ERR_OUTPUT_LIMIT. */

/* QWZ to QWD. */
int qwz_decode(const void *input, size_t size, qwz_buffer_t *output);

/* QWD to QWZ. */
int qwz_encode(const void *input, size_t size, qwz_buffer_t *output);

/* Safe on NULL or an empty buffer. Resets both fields for reuse. */
void qwz_free(qwz_buffer_t *buffer);

/* The returned string is static and never NULL. */
const char *qwz_strerror(int status);

#endif
