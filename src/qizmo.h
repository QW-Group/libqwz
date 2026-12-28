#ifndef QWZ_QIZMO_H
#define QWZ_QIZMO_H

#include <stdint.h>

/* Qizmo consumes the end marker without writing a QWD record. */
#define DEM_END                 3
#define MILLISECONDS_PER_SECOND 1000

#define DEGREES_PER_TURN        360
#define UNITS_PER_TURN          65536
#define DEGREES_PER_UNIT        ((float)DEGREES_PER_TURN / UNITS_PER_TURN)

/* Qizmo's compressed demo_cmd mask is distinct from the raw CM_* flags. */
#define QIZMO_CM_BUTTONS            (1u << 12)
#define QIZMO_CM_MSEC               (1u << 13)
#define QIZMO_CM_IMPULSE            (1u << 14)
#define QIZMO_CM_PREDICTION_MASK    0x203f

#define RAW_PACKET_MODE             0
#define NO_PLAYER_INDEX             UINT8_MAX

#define QIZMO_UNSUPPORTED_SVC_MIN   0x4a
#define SVC_QIZMOBLOCK_PAYLOAD_SIZE 162
#define SVC_QIZMOVOICE_PAYLOAD_SIZE 34

#define PLAYER_FRAME_DELTA          (1u << 6)
#define PLAYER_ORIGIN_HISTORY_MASK  (UINT8_MAX ^ PLAYER_FRAME_DELTA)

#define PLAYER_BUTTONS_XOR          (1u << 2)
#define PLAYER_IMPULSE_SET          (1u << 3)
#define PLAYER_COMMAND_MSEC_DELTA   (1u << 4)
#define PLAYER_MODEL_REMAP          (1u << 5)
#define PLAYER_SKIN_NUM_SET         (1u << 6)
#define PLAYER_EFFECTS_XOR          (1u << 7)
#define PLAYER_STATE_HISTORY_MASK                                              \
	(UINT8_MAX ^ PLAYER_IMPULSE_SET ^ PLAYER_MODEL_REMAP ^                 \
		PLAYER_SKIN_NUM_SET)

#define PLAYER_WEAPON_FRAME_DELTA  (1u << 6)
#define PLAYER_DEAD                (1u << 7)
#define PLAYER_MOTION_HISTORY_MASK (UINT8_MAX ^ PLAYER_WEAPON_FRAME_DELTA)

#define PLAYER_MSEC_SHORTCUT       (1u << 7)
#define PLAYER_MSEC_MASK           (PLAYER_MSEC_SHORTCUT - 1u)

/* New entities carry a number delta. Updates carry a run length. */
#define PACKET_ENTITY_HIGH_MASK_FLAG     (1u << 5)
#define PACKET_ENTITY_PAYLOAD_FLAG       (1u << 6)
#define PACKET_ENTITY_NEW_FLAG           (1u << 7)

#define PACKET_ENTITY_RUN_MASK           (PACKET_ENTITY_HIGH_MASK_FLAG - 1u)
#define PACKET_ENTITY_NUMBER_DELTA_MASK  (PACKET_ENTITY_PAYLOAD_FLAG - 1u)

#define PACKET_ENTITY_EXTENSION_CHUNK    UINT8_MAX
#define PACKET_ENTITY_RUN_EXTENSION_BASE (PACKET_ENTITY_RUN_MASK + 1u)
#define PACKET_ENTITY_NUMBER_EXTENSION_BASE                                    \
	(PACKET_ENTITY_NUMBER_DELTA_MASK + 1u)

/* A zero low mask is omitted from the stream. */
#define PACKET_ENTITY_LOW_MASK_FLAG  (1u << 6)

#define PACKET_ENTITY_MODEL_FLAG     (1u << 0)
#define PACKET_ENTITY_FRAME_FLAG     (1u << 1)
#define PACKET_ENTITY_COLOR_MAP_FLAG (1u << 2)
#define PACKET_ENTITY_SKIN_NUM_FLAG  (1u << 3)
#define PACKET_ENTITY_EFFECTS_FLAG   (1u << 4)
#define PACKET_ENTITY_ANGLE1_FLAG    (1u << 5)

/* Bit 6 selects a base player for sounds and an entity delta for beams. */
#define SOUND_BASE_PLAYER_REFERENCE (1u << 6)
#define BEAM_ENTITY_DELTA           (1u << 6)
#define COORDINATE_LAST_REFERENCE   (1u << 7)

#endif
