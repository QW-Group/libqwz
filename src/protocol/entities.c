#include "binary.h"
#include "parser.h"

void
qwz_raw_baseline(qwz_state_t *state)
{
	unsigned number = qwz_read_word(state);
	entity_t *e;
	int i;

	if (number >= ENTITIES) {
		qwz_fail(&state->codec, QWZ_ERR_BASELINE);
	}

	e = &state->baselines[number];
	e->number = number;
	e->model = qwz_read_byte(state);
	e->frame = qwz_read_byte(state);
	e->color = qwz_read_byte(state);
	e->skin = qwz_read_byte(state);

	for (i = 0; i < 3; i++) {
		e->origin[i] = qwz_read_word(state);
		e->angle[i] = qwz_read_byte(state);
	}
}
