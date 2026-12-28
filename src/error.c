#include "codec.h"

void
qwz_fail(qwz_codec_t *codec, int status)
{
	codec->error = status;
	longjmp(codec->abort, 1);
}

const char *
qwz_strerror(int status)
{
	switch (status) {
	case QWZ_OK:
		return "success";

	case QWZ_ERR_ARGUMENT:
		return "invalid argument";

	case QWZ_ERR_MEMORY:
		return "out of memory";

	case QWZ_ERR_OUTPUT_LIMIT:
		return "output limit exceeded";

	case QWZ_ERR_TRUNCATED:
		return "truncated arithmetic stream";

	case QWZ_ERR_INTERVAL:
		return "empty arithmetic interval";

	case QWZ_ERR_PROTOCOL:
		return "unsupported server protocol";

	case QWZ_ERR_RAW_OPCODE:
		return "unknown raw service opcode";

	case QWZ_ERR_COMPRESSED_OPCODE:
		return "unknown compressed service opcode";

	case QWZ_ERR_SHORT_PACKET:
		return "truncated raw packet";

	case QWZ_ERR_PACKET_SIZE:
		return "oversized packet";

	case QWZ_ERR_STRING:
		return "unterminated packet string";

	case QWZ_ERR_PLAYER_NAME:
		return "player name too long";

	case QWZ_ERR_PRECACHE:
		return "oversized precache list";

	case QWZ_ERR_PLAYER_COUNT:
		return "too many players in packet";

	case QWZ_ERR_ENTITY_COUNT:
		return "too many packet entities";

	case QWZ_ERR_BASELINE:
		return "invalid baseline index";

	case QWZ_ERR_ENTITY_INDEX:
		return "invalid packet entity index";

	case QWZ_ERR_DUPLICATE_ENTITY:
		return "duplicate packet entity";

	case QWZ_ERR_SHORT_QWD:
		return "truncated QWD record";

	case QWZ_ERR_TIMESTAMP:
		return "unrepresentable QWD timestamp";

	case QWZ_ERR_RECORD:
		return "unknown QWD record type";

	case QWZ_ERR_USERCMD:
		return "unrepresentable user command padding or angles";

	case QWZ_ERR_IMPULSE:
		return "zero impulse cannot replace a retained impulse";

	case QWZ_ERR_EMPTY_PACKET:
		return "zero-length QWD packet";

	default:
		return "unknown QWZ status";
	}
}
