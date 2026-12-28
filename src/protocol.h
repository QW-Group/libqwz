#ifndef QWZ_PROTOCOL_H
#define QWZ_PROTOCOL_H

#include <stdint.h>

#define PROTOCOL_VERSION_QW210        25
#define PROTOCOL_VERSION_QW221        26
#define PROTOCOL_VERSION_QW230        28

#define MAX_CLIENTS                   32
#define ENTITIES                      (1 << 9)

#define QW_SERVER_DATA_PLAYER_MASK    0x7f
#define QW_MOVEVARS_SIZE              (10 * 4)
#define UPDATE_USERINFO_USERID_SIZE   4

#define CLIENT_DATA_BYTE_MASK         0x70ff
#define CLIENT_DATA_FIXED_SIZE        12

#define QW_PACKET_ACK_OFFSET          4
#define QW_SERVER_PACKET_HEADER_SIZE  8
#define QW_SEQUENCE_MASK              0x7fffffffu
#define QW_CONNECTIONLESS_SEQUENCE    UINT32_MAX

#define PRINT_HIGH                    2
#define PRINT_CHAT                    3

#define SND_VOLUME                    (1u << 15)
#define SND_ATTENUATION               (1u << 14)
#define SOUND_ENTITY_SHIFT            3
#define SOUND_ENTITY_MASK             (ENTITIES - 1u)

#define COORDINATE_TRIPLET_SIZE       (3 * 2)
#define TEMP_ENTITY_BEAM_PAYLOAD_SIZE (2 + 2 * COORDINATE_TRIPLET_SIZE)
#define NAIL_PROJECTILE_SIZE          6

#define SVC_BAD                       0
#define SVC_NOP                       1
#define SVC_DISCONNECT                2
#define SVC_UPDATESTAT                3
#define SVC_VERSION                   4
#define SVC_SETVIEW                   5
#define SVC_SOUND                     6
#define SVC_TIME                      7
#define SVC_PRINT                     8
#define SVC_STUFFTEXT                 9
#define SVC_SETANGLE                  10
#define SVC_SERVERDATA                11
#define SVC_LIGHTSTYLE                12
#define SVC_UPDATENAME                13
#define SVC_UPDATEFRAGS               14
#define SVC_CLIENTDATA                15
#define SVC_STOPSOUND                 16
#define SVC_UPDATECOLORS              17
#define SVC_PARTICLE                  18
#define SVC_DAMAGE                    19
#define SVC_SPAWNSTATIC               20
#define SVC_SPAWNBASELINE             22
#define SVC_TEMP_ENTITY               23
#define SVC_SETPAUSE                  24
#define SVC_SIGNONNUM                 25
#define SVC_CENTERPRINT               26
#define SVC_KILLEDMONSTER             27
#define SVC_FOUNDSECRET               28
#define SVC_SPAWNSTATICSOUND          29
#define SVC_INTERMISSION              30
#define SVC_FINALE                    31
#define SVC_CDTRACK                   32
#define SVC_SELLSCREEN                33
#define SVC_SMALLKICK                 34
#define SVC_BIGKICK                   35
#define SVC_UPDATEPING                36
#define SVC_UPDATEENTERTIME           37
#define SVC_UPDATESTATLONG            38
#define SVC_MUZZLEFLASH               39
#define SVC_UPDATEUSERINFO            40
#define SVC_DOWNLOAD                  41
#define SVC_PLAYERINFO                42
#define SVC_NAILS                     43
#define SVC_CHOKECOUNT                44
#define SVC_MODELLIST                 45
#define SVC_SOUNDLIST                 46
#define SVC_PACKETENTITIES            47
#define SVC_DELTAPACKETENTITIES       48
#define SVC_MAXSPEED                  49
#define SVC_ENTGRAVITY                50
#define SVC_SETINFO                   51
#define SVC_SERVERINFO                52
#define SVC_UPDATEPL                  53
#define SVC_QIZMOSTRING               81
#define SVC_QIZMOBLOCK                82
#define SVC_QIZMOVOICE                83

#define TE_GUNSHOT                    2
#define TE_LIGHTNING1                 5
#define TE_LIGHTNING2                 6
#define TE_LIGHTNING3                 9
#define TE_BLOOD                      12

#define PF_MSEC                       (1u << 0)
#define PF_COMMAND                    (1u << 1)
#define PF_VELOCITY1                  (1u << 2)
#define PF_MODEL                      (1u << 5)
#define PF_SKINNUM                    (1u << 6)
#define PF_EFFECTS                    (1u << 7)
#define PF_WEAPONFRAME                (1u << 8)
#define PF_DEAD                       (1u << 9)

#define CM_ANGLE1                     (1u << 0)
#define CM_ANGLE3                     (1u << 1)
#define CM_FORWARD                    (1u << 2)
#define CM_SIDE                       (1u << 3)
#define CM_UP                         (1u << 4)
#define CM_BUTTONS                    (1u << 5)
#define CM_IMPULSE                    (1u << 6)
#define CM_ANGLE2                     (1u << 7)

/* The first nine bits carry the entity number. U_MOREBITS moves the
 * overlapping flags into a separate byte. */
#define U_CHECKMOREBITS (ENTITIES - 1u)
#define U_ORIGIN1       (1u << 9)
#define U_ANGLE2        (1u << 12)
#define U_FRAME         (1u << 13)
#define U_REMOVE        (1u << 14)
#define U_MOREBITS      (1u << 15)

#define U_ANGLE1        (1u << 0)
#define U_ANGLE3        (1u << 1)
#define U_MODEL         (1u << 2)
#define U_COLORMAP      (1u << 3)
#define U_SKIN          (1u << 4)
#define U_EFFECTS       (1u << 5)

/* U_REMOVE and U_MOREBITS apply only to the current update. */
#define ENTITY_FIELD_MASK (U_REMOVE - 1u)

extern const unsigned qwz_angle_bits[3];

#define DEM_CMD                  0
#define DEM_READ                 1
#define DEM_SET                  2

#define QWD_TIMESTAMP_SIZE       4
#define QWD_READ_SIZE_FIELD_SIZE 4
#define QWD_SET_PAYLOAD_SIZE     8
#define QWD_HEADER               (QWD_TIMESTAMP_SIZE + 1)
#define QWD_PACKET               (QWD_HEADER + QWD_READ_SIZE_FIELD_SIZE)
#define QWD_BODY                 (QWD_PACKET + QW_SERVER_PACKET_HEADER_SIZE)

/* QWD preserves the original usercmd padding regardless of host ABI. */
#define CMD_ANGLE_OFFSET      4
#define CMD_MOVEMENT_OFFSET   16
#define CMD_BUTTONS_OFFSET    22
#define CMD_IMPULSE_OFFSET    23
#define CMD_ANGLE_COPY_OFFSET 24
#define CMD_ANGLE_SIZE        (CMD_MOVEMENT_OFFSET - CMD_ANGLE_OFFSET)
#define CMD_PAYLOAD_SIZE      (CMD_ANGLE_COPY_OFFSET + CMD_ANGLE_SIZE)

#endif
