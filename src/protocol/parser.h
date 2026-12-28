#ifndef QWZ_PROTOCOL_PARSER_H
#define QWZ_PROTOCOL_PARSER_H

#include "state.h"

void qwz_raw_packet(qwz_state_t *state);
void qwz_raw_service(qwz_state_t *state, unsigned op);
unsigned qwz_raw_player(qwz_state_t *state);
void qwz_raw_baseline(qwz_state_t *state);
int qwz_raw_entities(qwz_state_t *state, int delta);

#endif
