#include "operations.h"
#include "protocol.h"
#include "qizmo.h"

/* Literal services have no length prefix, so the opcode fixes the size. */
int
qwz_literal_size(unsigned op)
{
	switch (op) {
	case SVC_NOP:
	case SVC_DISCONNECT:
	case SVC_KILLEDMONSTER:
	case SVC_FOUNDSECRET:
	case SVC_SELLSCREEN:
	case SVC_SMALLKICK:
	case SVC_BIGKICK:
		return 0;

	case SVC_SETPAUSE:
	case SVC_CDTRACK:
		return 1;

	case SVC_STOPSOUND:
		return 2;

	case SVC_SETANGLE:
		return 3;

	case SVC_MAXSPEED:
	case SVC_ENTGRAVITY:
		return 4;

	case SVC_UPDATEENTERTIME:
		return 5;

	case SVC_SPAWNSTATICSOUND:
	case SVC_INTERMISSION:
		return 9;

	case SVC_QIZMOBLOCK:
		return SVC_QIZMOBLOCK_PAYLOAD_SIZE;

	default:
		return -1;
	}
}

int
qwz_is_beam(unsigned type)
{
	return type == TE_LIGHTNING1 || type == TE_LIGHTNING2 ||
		type == TE_LIGHTNING3;
}

int
qwz_has_count(unsigned type)
{
	return type == TE_GUNSHOT || type == TE_BLOOD;
}

int
qwz_end_of_services(unsigned op)
{
	return op == SVC_BAD ||
		(op >= QIZMO_UNSUPPORTED_SVC_MIN &&
			(op < SVC_QIZMOSTRING || op > SVC_QIZMOVOICE));
}

/* An opcode without a compressed representation forces the whole packet
 * into raw mode. */
service_kind_t
qwz_service_kind(unsigned op)
{
	switch (op) {
	case SVC_PLAYERINFO:
		return SERVICE_PLAYER;

	case SVC_PACKETENTITIES:
	case SVC_DELTAPACKETENTITIES:
		return SERVICE_ENTITIES;

	case SVC_SOUND:
	case SVC_TEMP_ENTITY:
	case SVC_DAMAGE:
	case SVC_NAILS:
	case SVC_MUZZLEFLASH:
		return SERVICE_EFFECT;

	case SVC_PRINT:
	case SVC_STUFFTEXT:
	case SVC_CENTERPRINT:
	case SVC_LIGHTSTYLE:
	case SVC_QIZMOSTRING:
	case SVC_SERVERINFO:
	case SVC_SETINFO:
	case SVC_UPDATEUSERINFO:
		return SERVICE_TEXT;

	case SVC_UPDATEPING:
	case SVC_UPDATEPL:
	case SVC_UPDATEFRAGS:
	case SVC_UPDATESTAT:
	case SVC_UPDATESTATLONG:
	case SVC_CHOKECOUNT:
		return SERVICE_STATUS;

	case SVC_QIZMOVOICE:
		return SERVICE_VOICE;

	default:
		return qwz_literal_size(op) < 0 ? SERVICE_RAW : SERVICE_LITERAL;
	}
}
