#include <string.h>

#include "binary.h"
#include "dictionary.h"
#include "state.h"

/* Swap both directions of the permutation so each index stays unique. */
static void
remap_chunk(precache_t *list, const chunk_t *chunk, unsigned *position)
{
	uint8_t *direct = list->direct;
	unsigned i;

	for (i = 0; i < chunk->count && *position < BYTE_VALUE_COUNT; i++) {
		unsigned pos = (*position)++;
		unsigned candidate = chunk->indices[i];
		unsigned old = direct[pos];
		unsigned target = list->remap[candidate];

		if (!candidate || candidate == old) {
			continue;
		}

		direct[pos] = candidate;
		list->remap[candidate] = pos;
		direct[target] = old;
		list->remap[old] = target;
	}
}

static void
remap_list(precache_t *list, unsigned chunk_index)
{
	unsigned i;
	unsigned pos = 1;
	const chunk_t *chunk = list->chunks;

	for (i = 0; i < BYTE_VALUE_COUNT; i++) {
		list->direct[i] = (uint8_t)i;
		list->remap[i] = (uint8_t)i;
	}

	if (!list->count) {
		return;
	}

	while (chunk->count) {
		remap_chunk(list, chunk, &pos);
		chunk_index++;
		if (chunk_index >= list->count) {
			break;
		}

		chunk = &list->chunks[chunk_index];
	}
}

void
qwz_rebuild_remaps(qwz_state_t *state)
{
	remap_list(&state->sounds, 0);

	/* Qizmo reuses the sound chunk counter. Resetting it here would
	 * change the model indices on maps with several chunks. */
	remap_list(&state->models, state->sounds.count);
}

static void
add_chunk(precache_t *list, const chunk_t *chunk)
{
	unsigned i;

	for (i = 0; i < list->count; i++) {
		if (list->chunks[i].start == chunk->start) {
			return;
		}
	}

	if (list->count < MAX_LIST_CHUNKS) {
		list->chunks[list->count++] = *chunk;
	}
}

void
qwz_read_list(qwz_state_t *state, int model)
{
	precache_t *list = model ? &state->models : &state->sounds;
	chunk_t chunk = {0};
	const char *name;

	if (state->protocol >= PROTOCOL_VERSION_QW221) {
		chunk.start = qwz_read_byte(state);
	}

	if (!chunk.start) {
		list->count = 0;
	}

	if (!chunk.start && model) {
		qwz_reset_entity_history(state);
	}

	while (*(name = qwz_read_string(state))) {
		if (chunk.count == sizeof(chunk.indices)) {
			qwz_fail(&state->codec, QWZ_ERR_PRECACHE);
		}

		if (model && !strcmp(name, "progs/player.mdl")) {
			state->player_model = chunk.start + chunk.count + 1;
		}

		chunk.indices[chunk.count++] = qwz_precache_index(name, model);
	}

	if (state->protocol >= PROTOCOL_VERSION_QW221) {
		qwz_read_byte(state);
	}

	add_chunk(list, &chunk);
}
