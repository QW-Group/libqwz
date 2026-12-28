#ifndef QWZ_OPERATIONS_H
#define QWZ_OPERATIONS_H

typedef enum {
	SERVICE_RAW,
	SERVICE_LITERAL,
	SERVICE_PLAYER,
	SERVICE_ENTITIES,
	SERVICE_EFFECT,
	SERVICE_TEXT,
	SERVICE_STATUS,
	SERVICE_VOICE
} service_kind_t;

int qwz_literal_size(unsigned op);
int qwz_is_beam(unsigned type);
int qwz_has_count(unsigned type);

int qwz_end_of_services(unsigned op);
service_kind_t qwz_service_kind(unsigned op);

#endif
