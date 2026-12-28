#include <stddef.h>
#include <string.h>

#include "dictionary.h"
#include "dictionary_data.h"
#include "frequency.h"

const char *const *
qwz_dictionary(unsigned row)
{
	switch (row) {
	case FREQUENCY_CENTER:
		return center_text;

	case FREQUENCY_PRINT:
		return print_text;

	case FREQUENCY_CHAT:
		return chat_text;

	case FREQUENCY_STUFF:
		return stuff_text;

	case FREQUENCY_KEY:
		return info_keys;

	default:
		return NULL;
	}
}

unsigned
qwz_precache_index(const char *name, int model)
{
	const char *const *list = model ? models : sounds;
	unsigned low = 1;
	unsigned high = model ? sizeof(models) / sizeof(*models)
			      : sizeof(sounds) / sizeof(*sounds);

	while (low < high) {
		unsigned mid = (low + high) / 2;
		int cmp = strcmp(list[mid], name);

		if (!cmp) {
			return mid;
		}

		if (cmp < 0) {
			low = mid + 1;
		} else {
			high = mid;
		}
	}

	return 0;
}
