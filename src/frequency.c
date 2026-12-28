#include "dictionary.h"
#include "frequency.h"
#include "frequency_data.h"

static const uint32_t record_frequencies[] = {
	0x80000000,
	0xfffffc00,
	0xfffffe00,
	0xffffffff,
};

const qwz_model_t qwz_record_model = {
	record_frequencies,
	sizeof(record_frequencies) / sizeof(*record_frequencies),
};

/* Rows used only on the network leave gaps in the QWZ table indices. */
static const uint32_t *
frequencies(unsigned row)
{
	if (row >= FREQUENCY_CMD_MASK) {
		return command_cumulative +
			(row - FREQUENCY_CMD_MASK) * SYMBOLS;
	}

	if (row >= FREQUENCY_VOICE) {
		return voice_cumulative + (row - FREQUENCY_VOICE) * SYMBOLS;
	}

	return cumulative + row * SYMBOLS;
}

qwz_model_t
qwz_model(unsigned row)
{
	qwz_model_t model;

	model.cumulative = frequencies(row);
	model.count = SYMBOLS;

	if (row == FREQUENCY_DAMAGE_FROM) {
		model.count = 2;
	} else if (qwz_dictionary(row)) {
		model.count = PAIRED_SYMBOLS;
	}

	return model;
}
