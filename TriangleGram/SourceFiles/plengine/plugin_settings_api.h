#pragma once

#include <stdint.h>

#ifdef _WIN32
#define TG_PLUGIN_SETTINGS_CALL __cdecl
#else
#define TG_PLUGIN_SETTINGS_CALL
#endif

typedef struct TriangleGramPluginSettingsV1 {
	uint32_t size;
	uint32_t version;
	const char *schema;
	uint32_t schema_size;
	void (TG_PLUGIN_SETTINGS_CALL *changed)(const char *values, uint32_t size);
} TriangleGramPluginSettingsV1;

typedef const TriangleGramPluginSettingsV1 *(
	TG_PLUGIN_SETTINGS_CALL *TriangleGramGetPluginSettingsV1)(void);
