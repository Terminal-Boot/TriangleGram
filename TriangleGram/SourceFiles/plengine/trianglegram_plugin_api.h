#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#define TG_PLUGIN_CALL __cdecl
#define TG_PLUGIN_EXPORT extern "C" __declspec(dllexport)
#else
#define TG_PLUGIN_CALL
#define TG_PLUGIN_EXPORT extern "C" __attribute__((visibility("default")))
#endif

#ifndef __cplusplus
#ifdef _WIN32
#undef TG_PLUGIN_EXPORT
#define TG_PLUGIN_EXPORT __declspec(dllexport)
#else
#undef TG_PLUGIN_EXPORT
#define TG_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif
#endif

#define TG_PLUGIN_API_VERSION 1u

#define TG_PEER_UNKNOWN 0u
#define TG_PEER_USER 1u
#define TG_PEER_BOT 2u
#define TG_PEER_GROUP 3u
#define TG_PEER_CHANNEL 4u

#define TG_FILTER_NONE 0
#define TG_FILTER_HIDE 1
#define TG_FILTER_ALLOW 2

#define TG_OUTGOING_PASS 0
#define TG_OUTGOING_REPLACE 1
#define TG_OUTGOING_BLOCK 2

#define TG_COMMAND_PASS 0
#define TG_COMMAND_HANDLED 1
#define TG_COMMAND_REPLACE 2

#define TG_LOG_DEBUG 0u
#define TG_LOG_INFO 1u
#define TG_LOG_WARN 2u
#define TG_LOG_ERROR 3u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TriangleGramPeerInfoV1 {
	uint32_t size;
	uint64_t peer_id;
	uint64_t bare_id;
	uint32_t kind;
	uint32_t is_self;
	char name[256];
	char username[128];
} TriangleGramPeerInfoV1;

typedef struct TriangleGramMessageV1 {
	uint32_t size;
	uint64_t peer_id;
	uint64_t peer_bare_id;
	uint32_t peer_kind;
	int64_t message_id;
	uint64_t sender_id;
	uint64_t sender_bare_id;
	int64_t reply_to_msg_id;
	int64_t date;
	uint32_t is_outgoing;
	uint32_t is_deleted;
	uint32_t is_edited;
	uint32_t has_media;
	char peer_title[256];
	char sender_name[256];
	char sender_username[128];
	const char *text;
	uint32_t text_size;
} TriangleGramMessageV1;

typedef struct TriangleGramOutgoingMessageV1 {
	uint32_t size;
	uint64_t peer_id;
	uint64_t peer_bare_id;
	uint32_t peer_kind;
	int64_t reply_to_msg_id;
	const char *text;
	uint32_t text_size;
} TriangleGramOutgoingMessageV1;

typedef struct TriangleGramTextBufferV1 {
	uint32_t size;
	char *data;
	uint32_t capacity;
	uint32_t written;
} TriangleGramTextBufferV1;

typedef struct TriangleGramCommandContextV1 {
	uint32_t size;
	uint64_t peer_id;
	uint64_t peer_bare_id;
	uint32_t peer_kind;
	int64_t reply_to_msg_id;
	const char *command;
	const char *args;
	const char *raw_text;
} TriangleGramCommandContextV1;

typedef void (TG_PLUGIN_CALL *TriangleGramMainTaskV1)(void *user_data);

typedef int (TG_PLUGIN_CALL *TriangleGramCommandCallbackV1)(
	const TriangleGramCommandContextV1 *ctx,
	TriangleGramTextBufferV1 *replace_out,
	void *user_data);

typedef void (TG_PLUGIN_CALL *TriangleGramMessageActionCallbackV1)(
	const TriangleGramMessageV1 *msg,
	void *user_data);

typedef struct TriangleGramMenuBuilderV1 {
	uint32_t size;
	void *ctx;
	int (TG_PLUGIN_CALL *add_item)(
		void *ctx,
		const char *title_utf8,
		TriangleGramMessageActionCallbackV1 on_click,
		void *user_data);
} TriangleGramMenuBuilderV1;

typedef struct TriangleGramHostV1 {
	uint32_t size;
	uint32_t version;
	int32_t client_version;
	void *plugin_handle;

	void (TG_PLUGIN_CALL *log)(
		void *plugin_handle,
		uint32_t level,
		const char *message_utf8);
	void (TG_PLUGIN_CALL *show_toast)(
		void *plugin_handle,
		const char *text_utf8,
		uint32_t duration_ms);
	void (TG_PLUGIN_CALL *copy_to_clipboard)(
		void *plugin_handle,
		const char *text_utf8);
	int (TG_PLUGIN_CALL *open_chat)(
		void *plugin_handle,
		uint64_t peer_id,
		int64_t message_id);
	int (TG_PLUGIN_CALL *send_message)(
		void *plugin_handle,
		uint64_t peer_id,
		const char *text_utf8,
		int64_t reply_to_msg_id);
	int (TG_PLUGIN_CALL *get_self_info)(
		void *plugin_handle,
		TriangleGramPeerInfoV1 *out);
	int (TG_PLUGIN_CALL *get_active_chat)(
		void *plugin_handle,
		TriangleGramPeerInfoV1 *out);
	int (TG_PLUGIN_CALL *get_peer_info)(
		void *plugin_handle,
		uint64_t peer_id,
		TriangleGramPeerInfoV1 *out);
	int (TG_PLUGIN_CALL *run_on_main)(
		void *plugin_handle,
		TriangleGramMainTaskV1 fn,
		void *user_data);
	uint32_t (TG_PLUGIN_CALL *get_data_dir)(
		void *plugin_handle,
		char *buf,
		uint32_t buf_size);

	int (TG_PLUGIN_CALL *get_setting_bool)(
		void *plugin_handle,
		const char *key,
		int fallback);
	int (TG_PLUGIN_CALL *get_setting_int)(
		void *plugin_handle,
		const char *key,
		int fallback);
	uint32_t (TG_PLUGIN_CALL *get_setting_string)(
		void *plugin_handle,
		const char *key,
		char *buf,
		uint32_t buf_size);
	int (TG_PLUGIN_CALL *set_setting_bool)(
		void *plugin_handle,
		const char *key,
		int value);
	int (TG_PLUGIN_CALL *set_setting_int)(
		void *plugin_handle,
		const char *key,
		int value);
	int (TG_PLUGIN_CALL *set_setting_string)(
		void *plugin_handle,
		const char *key,
		const char *value);

	int (TG_PLUGIN_CALL *register_command)(
		void *plugin_handle,
		const char *command,
		const char *description,
		TriangleGramCommandCallbackV1 callback,
		void *user_data);
	int (TG_PLUGIN_CALL *register_message_action)(
		void *plugin_handle,
		const char *title_utf8,
		TriangleGramMessageActionCallbackV1 callback,
		void *user_data);
} TriangleGramHostV1;

typedef struct TriangleGramPluginV1 {
	uint32_t size;
	uint32_t version;
	char id[64];
	char name[128];
	char author[128];
	char version_str[32];
	char description[512];
	int32_t min_client_version;
	const char *settings_schema;
	uint32_t settings_schema_size;

	int (TG_PLUGIN_CALL *on_load)(const TriangleGramHostV1 *host);
	void (TG_PLUGIN_CALL *on_unload)(void);
	void (TG_PLUGIN_CALL *on_settings_changed)(
		const char *values_json,
		uint32_t values_size);
	int (TG_PLUGIN_CALL *on_outgoing_message)(
		const TriangleGramOutgoingMessageV1 *msg,
		TriangleGramTextBufferV1 *replace_out);
	void (TG_PLUGIN_CALL *on_incoming_message)(
		const TriangleGramMessageV1 *msg);
	int (TG_PLUGIN_CALL *on_filter_message)(
		const TriangleGramMessageV1 *msg);
	int (TG_PLUGIN_CALL *on_exclude_deleted)(
		const TriangleGramMessageV1 *msg);
	void (TG_PLUGIN_CALL *on_context_menu)(
		const TriangleGramMessageV1 *msg,
		const TriangleGramMenuBuilderV1 *menu);
} TriangleGramPluginV1;

typedef const TriangleGramPluginV1 *(
	TG_PLUGIN_CALL *TriangleGramGetPluginV1)(void);

#ifdef __cplusplus
}
#endif
