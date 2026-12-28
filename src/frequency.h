#ifndef QWZ_FREQUENCY_H
#define QWZ_FREQUENCY_H

#include <stdint.h>

#define SYMBOLS        256
#define PAIRED_SYMBOLS (SYMBOLS * 2)

/* Row numbers in compress.dat. Multibyte fields use consecutive rows. */
#define FREQUENCY_REFERENCE      0
#define FREQUENCY_PRIMARY_ORIGIN 1
#define FREQUENCY_PRIMARY_STATE  2
#define FREQUENCY_PRIMARY_MOTION 3
#define FREQUENCY_OPCODE         4

#define FREQUENCY_PLAYER_DELTA   5
#define FREQUENCY_MSEC           6
#define FREQUENCY_ORIGIN_MASK    7
#define FREQUENCY_COMMAND_MASK   8
#define FREQUENCY_STATE_MASK     9
#define FREQUENCY_MOTION_MASK    10
#define FREQUENCY_ORIGIN         11
#define FREQUENCY_FRAME          17
#define FREQUENCY_ANGLE_MOVE     18
#define FREQUENCY_ROLL           26
#define FREQUENCY_BUTTONS        28
#define FREQUENCY_IMPULSE        29
#define FREQUENCY_COMMAND_MSEC   30
#define FREQUENCY_VELOCITY       31
#define FREQUENCY_MODEL          37
#define FREQUENCY_SKIN           38
#define FREQUENCY_EFFECTS        39
#define FREQUENCY_WEAPON         40

#define FREQUENCY_ENTITY         41
#define FREQUENCY_NUMBER_EXT     42
#define FREQUENCY_MASK_HI        43
#define FREQUENCY_MASK_LO        44
#define FREQUENCY_ENTITY_MODEL   45
#define FREQUENCY_ENTITY_FRAME   46
#define FREQUENCY_ENTITY_COLOR   47
#define FREQUENCY_ENTITY_SKIN    48
#define FREQUENCY_ENTITY_EFFECTS 49
#define FREQUENCY_ENTITY_ORIGIN  50
#define FREQUENCY_ENTITY_ANGLE   52

#define FREQUENCY_STAT           63
#define FREQUENCY_STAT_VALUE     64
#define FREQUENCY_CHANNEL        65
#define FREQUENCY_VOLUME         67
#define FREQUENCY_ATTENUATION    68
#define FREQUENCY_SOUND          69
#define FREQUENCY_SOUND_FLAGS    70
#define FREQUENCY_COORD          71

#define FREQUENCY_PRINT_MODE     77
#define FREQUENCY_PRINT          78
#define FREQUENCY_CHAT           80
#define FREQUENCY_STUFF          82
#define FREQUENCY_FRAGS          84

#define FREQUENCY_ARMOR          86
#define FREQUENCY_BLOOD          87
#define FREQUENCY_DAMAGE_COORD   88
#define FREQUENCY_TEMP           94
#define FREQUENCY_BEAM           95
#define FREQUENCY_BEAM_FLAGS     97
#define FREQUENCY_TEMP_COORD     98
#define FREQUENCY_COUNT          104

#define FREQUENCY_CENTER         105
#define FREQUENCY_PING           107
#define FREQUENCY_STAT_LONG      109
#define FREQUENCY_USERID         114
#define FREQUENCY_USERINFO       115
#define FREQUENCY_NAILS          116
#define FREQUENCY_NAIL           117
#define FREQUENCY_CHOKE          123

#define FREQUENCY_KEY            124
#define FREQUENCY_VALUE          126
#define FREQUENCY_SERVERINFO     127
#define FREQUENCY_LOSS           128
#define FREQUENCY_SLOT           129
#define FREQUENCY_SLOT_DELTA     130
#define FREQUENCY_BYTE           131
#define FREQUENCY_DAMAGE_FROM    132

#define FREQUENCY_VOICE          180

#define FREQUENCY_CMD_MASK       224
#define FREQUENCY_CMD_WORD       226
#define FREQUENCY_CMD_BUTTONS    238
#define FREQUENCY_CMD_IMPULSE    239
#define FREQUENCY_CMD_MSEC       240
#define FREQUENCY_TIME           241
#define FREQUENCY_MODE           242

typedef struct {
	const uint32_t *cumulative;
	unsigned count;
} qwz_model_t;

extern const qwz_model_t qwz_record_model;
qwz_model_t qwz_model(unsigned row);

#endif
