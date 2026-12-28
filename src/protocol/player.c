#include "binary.h"
#include "parser.h"
#include "qizmo.h"

static void
read_command(qwz_state_t *state, player_t *p)
{
	unsigned cmd = qwz_read_byte(state);

	/* The stream stores the first two angles in reverse predictor order. */
	if (cmd & CM_ANGLE1) {
		p->angle[1] = qwz_read_word(state);
	}

	if (cmd & CM_ANGLE2) {
		p->angle[0] = qwz_read_word(state);
	}

	if (cmd & CM_ANGLE3) {
		qwz_read_word(state);
	}

	if (cmd & CM_FORWARD) {
		p->move[0] = qwz_read_word(state);
	}

	if (cmd & CM_SIDE) {
		p->move[1] = qwz_read_word(state);
	}

	if (cmd & CM_UP) {
		p->up = qwz_read_word(state);
	}

	if (cmd & CM_BUTTONS) {
		p->buttons = qwz_read_byte(state);
	}

	if (cmd & CM_IMPULSE) {
		p->impulse = qwz_read_byte(state);
	}

	p->command_msec = qwz_read_byte(state);
}

unsigned
qwz_raw_player(qwz_state_t *state)
{
	player_t *p = qwz_add_player(state, qwz_read_byte(state));
	unsigned flags = qwz_read_word(state);
	int i;

	qwz_read_vector(state, p->origin);
	p->frame = qwz_read_byte(state);

	if (flags & PF_DEAD) {
		p->motion_mask = PLAYER_DEAD;
	}

	if (flags & PF_MSEC) {
		p->msec = qwz_read_byte(state);
	}

	if (flags & PF_COMMAND) {
		read_command(state, p);
	}

	for (i = 0; i < 3; i++) {
		if (flags & (PF_VELOCITY1 << i)) {
			p->velocity[i] = qwz_read_word(state);
		}
	}

	if (flags & PF_MODEL) {
		p->model = qwz_read_byte(state);
	}

	if (flags & PF_SKINNUM) {
		p->skin = qwz_read_byte(state);
	}

	if (flags & PF_EFFECTS) {
		p->effects = qwz_read_byte(state);
	}

	if (flags & PF_WEAPONFRAME) {
		p->weapon = qwz_read_byte(state);
	}

	return flags;
}
