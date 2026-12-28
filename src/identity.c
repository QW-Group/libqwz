#include <string.h>

#include "binary.h"
#include "state.h"

static void
set_name(qwz_state_t *state, unsigned slot, const char *name, size_t length)
{
	if (slot >= MAX_CLIENTS) {
		return;
	}

	if (length >= sizeof(state->names[slot])) {
		qwz_fail(&state->codec, QWZ_ERR_PLAYER_NAME);
	}

	memcpy(state->names[slot], name, length);
	state->names[slot][length] = 0;
}

static void
parse_userinfo(qwz_state_t *state, unsigned slot, const char *info)
{
	const char *key = strchr(info, '\\');
	const char *value;
	const char *end;
	size_t length;

	while (key) {
		key++;
		value = strchr(key, '\\');
		if (!value) {
			break;
		}

		end = strchr(value + 1, '\\');

		if (value - key != 4 || memcmp(key, "name", 4)) {
			key = end;
			continue;
		}

		value++;
		length = end ? (size_t)(end - value) : strlen(value);

		if (!end && length && value[length - 1] == '"') {
			length--;
		}

		set_name(state, slot, value, length);
		return;
	}

	set_name(state, slot, "", 0);
}

void
qwz_identity(qwz_state_t *state, unsigned op)
{
	unsigned slot = qwz_read_byte(state);
	const char *key;
	const char *name;

	if (op == SVC_UPDATEUSERINFO) {
		qwz_read_bytes(state, UPDATE_USERINFO_USERID_SIZE);
		parse_userinfo(state, slot, qwz_read_string(state));
		return;
	}

	key = op == SVC_SETINFO ? qwz_read_string(state) : "name";
	name = qwz_read_string(state);

	if (!strcmp(key, "name")) {
		set_name(state, slot, name, strlen(name));
	}
}
