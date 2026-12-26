#pragma once

#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
#define TG_REPUTATION_CALL __cdecl
#else
#define TG_REPUTATION_CALL
#endif

#define TG_REPUTATION_API_VERSION 1u
#define TG_REPUTATION_USER 1u
#define TG_REPUTATION_BOT 2u
#define TG_REPUTATION_CHANNEL 3u

typedef struct TriangleGramReputationEntryV1 {
	uint32_t size;
	char evidence[2048];
} TriangleGramReputationEntryV1;

typedef struct TriangleGramReputationPluginV1 {
	uint32_t size;
	uint32_t version;
	char id[32];
	char name[64];
	char description[256];
	int (TG_REPUTATION_CALL *start)(const wchar_t *cachePath);
	void (TG_REPUTATION_CALL *stop)(void);
	uint64_t (TG_REPUTATION_CALL *revision)(void);
	int (TG_REPUTATION_CALL *lookup)(
		uint64_t peerId,
		uint32_t peerKind,
		TriangleGramReputationEntryV1 *entry);
} TriangleGramReputationPluginV1;

typedef const TriangleGramReputationPluginV1 *(
	TG_REPUTATION_CALL *TriangleGramGetReputationPluginV1)(void);
