#pragma once

#include "trianglegram_plugin_api.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tg {

enum class PeerKind : uint32_t {
	Unknown = TG_PEER_UNKNOWN,
	User = TG_PEER_USER,
	Bot = TG_PEER_BOT,
	Group = TG_PEER_GROUP,
	Channel = TG_PEER_CHANNEL,
};

enum class LogLevel : uint32_t {
	Debug = TG_LOG_DEBUG,
	Info = TG_LOG_INFO,
	Warn = TG_LOG_WARN,
	Error = TG_LOG_ERROR,
};

enum class FilterDecision : int {
	None = TG_FILTER_NONE,
	Hide = TG_FILTER_HIDE,
	Allow = TG_FILTER_ALLOW,
};

struct PeerInfo {
	uint64_t peerId = 0;
	uint64_t bareId = 0;
	PeerKind kind = PeerKind::Unknown;
	bool isSelf = false;
	std::string name;
	std::string username;

	static PeerInfo fromRaw(const TriangleGramPeerInfoV1 &raw) {
		PeerInfo out;
		out.peerId = raw.peer_id;
		out.bareId = raw.bare_id;
		out.kind = static_cast<PeerKind>(raw.kind);
		out.isSelf = raw.is_self != 0;
		out.name = raw.name;
		out.username = raw.username;
		return out;
	}
};

struct Message {
	uint64_t peerId = 0;
	uint64_t peerBareId = 0;
	PeerKind peerKind = PeerKind::Unknown;
	int64_t messageId = 0;
	uint64_t senderId = 0;
	uint64_t senderBareId = 0;
	int64_t replyToMsgId = 0;
	int64_t date = 0;
	bool isOutgoing = false;
	bool isDeleted = false;
	bool isEdited = false;
	bool hasMedia = false;
	std::string peerTitle;
	std::string senderName;
	std::string senderUsername;
	std::string text;

	static Message fromRaw(const TriangleGramMessageV1 &raw) {
		Message out;
		out.peerId = raw.peer_id;
		out.peerBareId = raw.peer_bare_id;
		out.peerKind = static_cast<PeerKind>(raw.peer_kind);
		out.messageId = raw.message_id;
		out.senderId = raw.sender_id;
		out.senderBareId = raw.sender_bare_id;
		out.replyToMsgId = raw.reply_to_msg_id;
		out.date = raw.date;
		out.isOutgoing = raw.is_outgoing != 0;
		out.isDeleted = raw.is_deleted != 0;
		out.isEdited = raw.is_edited != 0;
		out.hasMedia = raw.has_media != 0;
		out.peerTitle = raw.peer_title;
		out.senderName = raw.sender_name;
		out.senderUsername = raw.sender_username;
		out.text = (raw.text && raw.text_size)
			? std::string(raw.text, raw.text_size)
			: std::string();
		return out;
	}
};

struct OutgoingMessage {
	uint64_t peerId = 0;
	uint64_t peerBareId = 0;
	PeerKind peerKind = PeerKind::Unknown;
	int64_t replyToMsgId = 0;
	std::string text;

	static OutgoingMessage fromRaw(const TriangleGramOutgoingMessageV1 &raw) {
		OutgoingMessage out;
		out.peerId = raw.peer_id;
		out.peerBareId = raw.peer_bare_id;
		out.peerKind = static_cast<PeerKind>(raw.peer_kind);
		out.replyToMsgId = raw.reply_to_msg_id;
		out.text = (raw.text && raw.text_size)
			? std::string(raw.text, raw.text_size)
			: std::string();
		return out;
	}
};

struct OutgoingAction {
	int code = TG_OUTGOING_PASS;
	std::string replacement;

	static OutgoingAction pass() { return { TG_OUTGOING_PASS, {} }; }
	static OutgoingAction block() { return { TG_OUTGOING_BLOCK, {} }; }
	static OutgoingAction replace(std::string text) {
		return { TG_OUTGOING_REPLACE, std::move(text) };
	}
};

struct CommandContext {
	uint64_t peerId = 0;
	uint64_t peerBareId = 0;
	PeerKind peerKind = PeerKind::Unknown;
	int64_t replyToMsgId = 0;
	std::string command;
	std::string args;
	std::string rawText;

	static CommandContext fromRaw(const TriangleGramCommandContextV1 &raw) {
		CommandContext out;
		out.peerId = raw.peer_id;
		out.peerBareId = raw.peer_bare_id;
		out.peerKind = static_cast<PeerKind>(raw.peer_kind);
		out.replyToMsgId = raw.reply_to_msg_id;
		out.command = raw.command ? raw.command : "";
		out.args = raw.args ? raw.args : "";
		out.rawText = raw.raw_text ? raw.raw_text : "";
		return out;
	}
};

struct CommandAction {
	int code = TG_COMMAND_HANDLED;
	std::string replacement;

	static CommandAction pass() { return { TG_COMMAND_PASS, {} }; }
	static CommandAction handled() { return { TG_COMMAND_HANDLED, {} }; }
	static CommandAction replace(std::string text) {
		return { TG_COMMAND_REPLACE, std::move(text) };
	}
};

struct PluginMeta {
	std::string id;
	std::string name;
	std::string author;
	std::string version = "1.0.0";
	std::string description;
	int32_t minClientVersion = 0;
};

namespace detail {

inline std::string EscapeJson(const std::string &in) {
	auto out = std::string();
	out.reserve(in.size() + 8);
	for (unsigned char ch : in) {
		switch (ch) {
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\b': out += "\\b"; break;
		case '\f': out += "\\f"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if (ch < 0x20) {
				char buf[8];
				const char hex[] = "0123456789abcdef";
				buf[0] = '\\';
				buf[1] = 'u';
				buf[2] = '0';
				buf[3] = '0';
				buf[4] = hex[(ch >> 4) & 0xF];
				buf[5] = hex[ch & 0xF];
				buf[6] = '\0';
				out += buf;
			} else {
				out.push_back(static_cast<char>(ch));
			}
			break;
		}
	}
	return out;
}

template <size_t N>
inline void CopyText(char (&dst)[N], const std::string &src) {
	const auto len = std::min(src.size(), N - 1);
	if (len > 0) {
		std::memcpy(dst, src.data(), len);
	}
	dst[len] = '\0';
}

inline void WriteTextBuffer(TriangleGramTextBufferV1 *out, const std::string &text) {
	if (!out || !out->data || out->capacity == 0) {
		return;
	}
	const auto len = std::min<size_t>(text.size(), out->capacity - 1);
	if (len > 0) {
		std::memcpy(out->data, text.data(), len);
	}
	out->data[len] = '\0';
	out->written = static_cast<uint32_t>(len);
}

}

class SettingsBuilder {
public:
	SettingsBuilder &header(const std::string &title) {
		_items.push_back("{\"type\":\"header\",\"title\":\"" + detail::EscapeJson(title) + "\"}");
		return *this;
	}

	SettingsBuilder &divider() {
		_items.push_back("{\"type\":\"divider\"}");
		return *this;
	}

	SettingsBuilder &text(const std::string &title) {
		_items.push_back("{\"type\":\"text\",\"title\":\"" + detail::EscapeJson(title) + "\"}");
		return *this;
	}

	SettingsBuilder &toggle(
			const std::string &key,
			const std::string &title,
			bool defaultValue,
			const std::string &description = {}) {
		auto s = std::string("{\"type\":\"switch\",\"key\":\"")
			+ detail::EscapeJson(key)
			+ "\",\"title\":\"" + detail::EscapeJson(title)
			+ "\",\"default\":" + (defaultValue ? "true" : "false");
		if (!description.empty()) {
			s += ",\"description\":\"" + detail::EscapeJson(description) + "\"";
		}
		s += "}";
		_items.push_back(std::move(s));
		return *this;
	}

	SettingsBuilder &input(
			const std::string &key,
			const std::string &title,
			const std::string &defaultValue = {},
			int maxLength = 256,
			const std::string &description = {}) {
		auto s = std::string("{\"type\":\"input\",\"key\":\"")
			+ detail::EscapeJson(key)
			+ "\",\"title\":\"" + detail::EscapeJson(title)
			+ "\",\"default\":\"" + detail::EscapeJson(defaultValue)
			+ "\",\"maxLength\":" + std::to_string(std::clamp(maxLength, 1, 1024));
		if (!description.empty()) {
			s += ",\"description\":\"" + detail::EscapeJson(description) + "\"";
		}
		s += "}";
		_items.push_back(std::move(s));
		return *this;
	}

	SettingsBuilder &selector(
			const std::string &key,
			const std::string &title,
			const std::vector<std::string> &options,
			int defaultIndex = 0,
			const std::string &description = {}) {
		auto s = std::string("{\"type\":\"selector\",\"key\":\"")
			+ detail::EscapeJson(key)
			+ "\",\"title\":\"" + detail::EscapeJson(title)
			+ "\",\"options\":[";
		for (size_t i = 0; i < options.size(); ++i) {
			if (i > 0) s += ',';
			s += "\"" + detail::EscapeJson(options[i]) + "\"";
		}
		s += "],\"default\":" + std::to_string(std::max(0, defaultIndex));
		if (!description.empty()) {
			s += ",\"description\":\"" + detail::EscapeJson(description) + "\"";
		}
		s += "}";
		_items.push_back(std::move(s));
		return *this;
	}

	bool empty() const {
		return _items.empty();
	}

	std::string buildJson(const PluginMeta &meta) const {
		if (_items.empty()) {
			return {};
		}
		auto json = std::string("{");
		json += "\"name\":\"" + detail::EscapeJson(meta.name) + "\"";
		if (!meta.author.empty()) {
			json += ",\"author\":\"" + detail::EscapeJson(meta.author) + "\"";
		}
		if (!meta.version.empty()) {
			json += ",\"version\":\"" + detail::EscapeJson(meta.version) + "\"";
		}
		if (meta.minClientVersion > 0) {
			json += ",\"minClientVersion\":" + std::to_string(meta.minClientVersion);
		}
		json += ",\"items\":[";
		for (size_t i = 0; i < _items.size(); ++i) {
			if (i > 0) json += ',';
			json += _items[i];
		}
		json += "]}";
		return json;
	}

private:
	std::vector<std::string> _items;
};

class MenuBuilder {
public:
	using Callback = std::function<void(const Message &)>;

	MenuBuilder(
		const TriangleGramMenuBuilderV1 *raw,
		std::vector<std::unique_ptr<Callback>> &storage)
	: _raw(raw)
	, _storage(storage) {
	}

	bool addItem(const std::string &title, Callback callback) {
		if (!_raw || !_raw->add_item || !callback) {
			return false;
		}
		auto holder = std::make_unique<Callback>(std::move(callback));
		auto *ptr = holder.get();
		_storage.push_back(std::move(holder));
		return _raw->add_item(_raw->ctx, title.c_str(), &Invoke, ptr) != 0;
	}

private:
	static void TG_PLUGIN_CALL Invoke(const TriangleGramMessageV1 *msg, void *userData) {
		auto *cb = static_cast<Callback*>(userData);
		if (cb && *cb && msg) {
			try {
				(*cb)(Message::fromRaw(*msg));
			} catch (...) {
			}
		}
	}

	const TriangleGramMenuBuilderV1 *_raw = nullptr;
	std::vector<std::unique_ptr<Callback>> &_storage;
};

class Host {
public:
	using CommandHandler = std::function<CommandAction(const CommandContext &)>;
	using MessageActionHandler = std::function<void(const Message &)>;

	void bind(const TriangleGramHostV1 *raw) {
		_raw = raw;
		_commands.clear();
		_actions.clear();
	}

	void reset() {
		_raw = nullptr;
		_commands.clear();
		_actions.clear();
	}

	bool valid() const {
		return _raw != nullptr;
	}

	int32_t clientVersion() const {
		return _raw ? _raw->client_version : 0;
	}

	void log(LogLevel level, const std::string &message) const {
		if (_raw && _raw->log) {
			_raw->log(_raw->plugin_handle, static_cast<uint32_t>(level), message.c_str());
		}
	}

	void logInfo(const std::string &message) const { log(LogLevel::Info, message); }
	void logWarn(const std::string &message) const { log(LogLevel::Warn, message); }
	void logError(const std::string &message) const { log(LogLevel::Error, message); }

	void showToast(const std::string &text, uint32_t durationMs = 0) const {
		if (_raw && _raw->show_toast) {
			_raw->show_toast(_raw->plugin_handle, text.c_str(), durationMs);
		}
	}

	void copyToClipboard(const std::string &text) const {
		if (_raw && _raw->copy_to_clipboard) {
			_raw->copy_to_clipboard(_raw->plugin_handle, text.c_str());
		}
	}

	bool openChat(uint64_t peerId, int64_t messageId = 0) const {
		return _raw && _raw->open_chat
			&& _raw->open_chat(_raw->plugin_handle, peerId, messageId) != 0;
	}

	bool sendMessage(uint64_t peerId, const std::string &text, int64_t replyToMsgId = 0) const {
		return _raw && _raw->send_message
			&& _raw->send_message(_raw->plugin_handle, peerId, text.c_str(), replyToMsgId) != 0;
	}

	bool sendToActiveChat(const std::string &text, int64_t replyToMsgId = 0) const {
		return sendMessage(0, text, replyToMsgId);
	}

	std::optional<PeerInfo> selfInfo() const {
		if (!_raw || !_raw->get_self_info) {
			return std::nullopt;
		}
		auto info = TriangleGramPeerInfoV1{};
		info.size = sizeof(info);
		if (_raw->get_self_info(_raw->plugin_handle, &info) == 0) {
			return std::nullopt;
		}
		return PeerInfo::fromRaw(info);
	}

	std::optional<PeerInfo> activeChat() const {
		if (!_raw || !_raw->get_active_chat) {
			return std::nullopt;
		}
		auto info = TriangleGramPeerInfoV1{};
		info.size = sizeof(info);
		if (_raw->get_active_chat(_raw->plugin_handle, &info) == 0) {
			return std::nullopt;
		}
		return PeerInfo::fromRaw(info);
	}

	std::optional<PeerInfo> peerInfo(uint64_t peerId) const {
		if (!_raw || !_raw->get_peer_info) {
			return std::nullopt;
		}
		auto info = TriangleGramPeerInfoV1{};
		info.size = sizeof(info);
		if (_raw->get_peer_info(_raw->plugin_handle, peerId, &info) == 0) {
			return std::nullopt;
		}
		return PeerInfo::fromRaw(info);
	}

	bool runOnMain(std::function<void()> task) const {
		if (!_raw || !_raw->run_on_main || !task) {
			return false;
		}
		auto *heapTask = new std::function<void()>(std::move(task));
		if (_raw->run_on_main(_raw->plugin_handle, &InvokeMainTask, heapTask) == 0) {
			delete heapTask;
			return false;
		}
		return true;
	}

	std::string dataDir() const {
		if (!_raw || !_raw->get_data_dir) {
			return {};
		}
		char buf[1024]{};
		const auto len = _raw->get_data_dir(_raw->plugin_handle, buf, sizeof(buf));
		return std::string(buf, std::min<size_t>(len, sizeof(buf) - 1));
	}

	bool getBool(const std::string &key, bool fallback = false) const {
		if (!_raw || !_raw->get_setting_bool) {
			return fallback;
		}
		return _raw->get_setting_bool(_raw->plugin_handle, key.c_str(), fallback ? 1 : 0) != 0;
	}

	int getInt(const std::string &key, int fallback = 0) const {
		if (!_raw || !_raw->get_setting_int) {
			return fallback;
		}
		return _raw->get_setting_int(_raw->plugin_handle, key.c_str(), fallback);
	}

	std::string getString(const std::string &key, const std::string &fallback = {}) const {
		if (!_raw || !_raw->get_setting_string) {
			return fallback;
		}
		char buf[2048]{};
		const auto len = _raw->get_setting_string(_raw->plugin_handle, key.c_str(), buf, sizeof(buf));
		if (len == 0 && buf[0] == '\0') {
			return fallback;
		}
		return std::string(buf, std::min<size_t>(len, sizeof(buf) - 1));
	}

	bool setBool(const std::string &key, bool value) const {
		return _raw && _raw->set_setting_bool
			&& _raw->set_setting_bool(_raw->plugin_handle, key.c_str(), value ? 1 : 0) != 0;
	}

	bool setInt(const std::string &key, int value) const {
		return _raw && _raw->set_setting_int
			&& _raw->set_setting_int(_raw->plugin_handle, key.c_str(), value) != 0;
	}

	bool setString(const std::string &key, const std::string &value) const {
		return _raw && _raw->set_setting_string
			&& _raw->set_setting_string(_raw->plugin_handle, key.c_str(), value.c_str()) != 0;
	}

	bool addCommand(
			const std::string &command,
			const std::string &description,
			CommandHandler handler) {
		if (!_raw || !_raw->register_command || !handler) {
			return false;
		}
		auto holder = std::make_unique<CommandHandler>(std::move(handler));
		auto *ptr = holder.get();
		if (_raw->register_command(
				_raw->plugin_handle,
				command.c_str(),
				description.c_str(),
				&InvokeCommand,
				ptr) == 0) {
			return false;
		}
		_commands.push_back(std::move(holder));
		return true;
	}

	bool addMessageAction(const std::string &title, MessageActionHandler handler) {
		if (!_raw || !_raw->register_message_action || !handler) {
			return false;
		}
		auto holder = std::make_unique<MessageActionHandler>(std::move(handler));
		auto *ptr = holder.get();
		if (_raw->register_message_action(
				_raw->plugin_handle,
				title.c_str(),
				&InvokeMessageAction,
				ptr) == 0) {
			return false;
		}
		_actions.push_back(std::move(holder));
		return true;
	}

private:
	static void TG_PLUGIN_CALL InvokeMainTask(void *userData) {
		auto task = std::unique_ptr<std::function<void()>>(
			static_cast<std::function<void()>*>(userData));
		if (task && *task) {
			try {
				(*task)();
			} catch (...) {
			}
		}
	}

	static int TG_PLUGIN_CALL InvokeCommand(
			const TriangleGramCommandContextV1 *ctx,
			TriangleGramTextBufferV1 *replaceOut,
			void *userData) {
		auto *handler = static_cast<CommandHandler*>(userData);
		if (!handler || !*handler || !ctx) {
			return TG_COMMAND_PASS;
		}
		try {
			const auto res = (*handler)(CommandContext::fromRaw(*ctx));
			if (res.code == TG_COMMAND_REPLACE) {
				detail::WriteTextBuffer(replaceOut, res.replacement);
			}
			return res.code;
		} catch (...) {
			return TG_COMMAND_PASS;
		}
	}

	static void TG_PLUGIN_CALL InvokeMessageAction(
			const TriangleGramMessageV1 *msg,
			void *userData) {
		auto *handler = static_cast<MessageActionHandler*>(userData);
		if (!handler || !*handler || !msg) {
			return;
		}
		try {
			(*handler)(Message::fromRaw(*msg));
		} catch (...) {
		}
	}

	const TriangleGramHostV1 *_raw = nullptr;
	std::vector<std::unique_ptr<CommandHandler>> _commands;
	std::vector<std::unique_ptr<MessageActionHandler>> _actions;
};

class Plugin {
public:
	virtual ~Plugin() = default;

	virtual PluginMeta meta() const = 0;
	virtual SettingsBuilder settings() const { return {}; }
	virtual bool onLoad(Host &) { return true; }
	virtual void onUnload() {}
	virtual void onSettingsChanged(const std::string &) {}
	virtual OutgoingAction onOutgoing(const OutgoingMessage &) { return OutgoingAction::pass(); }
	virtual void onIncoming(const Message &) {}
	virtual FilterDecision onFilter(const Message &) { return FilterDecision::None; }
	virtual bool onExcludeDeleted(const Message &) { return false; }
	virtual void onContextMenu(const Message &, MenuBuilder &) {}

protected:
	Host &host() { return _host; }
	const Host &host() const { return _host; }

private:
	template <typename T>
	friend class PluginBridge;

	Host _host;
};

template <typename PluginType>
class PluginBridge {
public:
	static const TriangleGramPluginV1 *descriptor() {
		auto &self = instance();
		if (!self.initialized) {
			self.init();
		}
		return &self.api;
	}

private:
	static PluginBridge &instance() {
		static PluginBridge bridge;
		return bridge;
	}

	void init() {
		plugin = std::make_unique<PluginType>();
		const auto m = plugin->meta();
		schemaJson = plugin->settings().buildJson(m);
		api = TriangleGramPluginV1{};
		api.size = sizeof(TriangleGramPluginV1);
		api.version = TG_PLUGIN_API_VERSION;
		detail::CopyText(api.id, m.id);
		detail::CopyText(api.name, m.name);
		detail::CopyText(api.author, m.author);
		detail::CopyText(api.version_str, m.version);
		detail::CopyText(api.description, m.description);
		api.min_client_version = m.minClientVersion;
		if (!schemaJson.empty()) {
			api.settings_schema = schemaJson.c_str();
			api.settings_schema_size = static_cast<uint32_t>(schemaJson.size());
		}
		api.on_load = &OnLoad;
		api.on_unload = &OnUnload;
		api.on_settings_changed = &OnSettingsChanged;
		api.on_outgoing_message = &OnOutgoing;
		api.on_incoming_message = &OnIncoming;
		api.on_filter_message = &OnFilter;
		api.on_exclude_deleted = &OnExcludeDeleted;
		api.on_context_menu = &OnContextMenu;
		initialized = true;
	}

	static int TG_PLUGIN_CALL OnLoad(const TriangleGramHostV1 *rawHost) {
		auto &self = instance();
		if (!self.plugin) {
			return 0;
		}
		self.plugin->_host.bind(rawHost);
		try {
			return self.plugin->onLoad(self.plugin->_host) ? 1 : 0;
		} catch (...) {
			return 0;
		}
	}

	static void TG_PLUGIN_CALL OnUnload() {
		auto &self = instance();
		if (!self.plugin) {
			return;
		}
		try {
			self.plugin->onUnload();
		} catch (...) {
		}
		self.menuCallbacks.clear();
		self.plugin->_host.reset();
	}

	static void TG_PLUGIN_CALL OnSettingsChanged(const char *json, uint32_t size) {
		auto &self = instance();
		if (!self.plugin) {
			return;
		}
		try {
			self.plugin->onSettingsChanged(
				(json && size) ? std::string(json, size) : std::string());
		} catch (...) {
		}
	}

	static int TG_PLUGIN_CALL OnOutgoing(
			const TriangleGramOutgoingMessageV1 *msg,
			TriangleGramTextBufferV1 *replaceOut) {
		auto &self = instance();
		if (!self.plugin || !msg) {
			return TG_OUTGOING_PASS;
		}
		try {
			const auto action = self.plugin->onOutgoing(OutgoingMessage::fromRaw(*msg));
			if (action.code == TG_OUTGOING_REPLACE) {
				detail::WriteTextBuffer(replaceOut, action.replacement);
			}
			return action.code;
		} catch (...) {
			return TG_OUTGOING_PASS;
		}
	}

	static void TG_PLUGIN_CALL OnIncoming(const TriangleGramMessageV1 *msg) {
		auto &self = instance();
		if (!self.plugin || !msg) {
			return;
		}
		try {
			self.plugin->onIncoming(Message::fromRaw(*msg));
		} catch (...) {
		}
	}

	static int TG_PLUGIN_CALL OnFilter(const TriangleGramMessageV1 *msg) {
		auto &self = instance();
		if (!self.plugin || !msg) {
			return TG_FILTER_NONE;
		}
		try {
			return static_cast<int>(self.plugin->onFilter(Message::fromRaw(*msg)));
		} catch (...) {
			return TG_FILTER_NONE;
		}
	}

	static int TG_PLUGIN_CALL OnExcludeDeleted(const TriangleGramMessageV1 *msg) {
		auto &self = instance();
		if (!self.plugin || !msg) {
			return 0;
		}
		try {
			return self.plugin->onExcludeDeleted(Message::fromRaw(*msg)) ? 1 : 0;
		} catch (...) {
			return 0;
		}
	}

	static void TG_PLUGIN_CALL OnContextMenu(
			const TriangleGramMessageV1 *msg,
			const TriangleGramMenuBuilderV1 *rawMenu) {
		auto &self = instance();
		if (!self.plugin || !msg || !rawMenu) {
			return;
		}
		self.menuCallbacks.clear();
		auto builder = MenuBuilder(rawMenu, self.menuCallbacks);
		try {
			self.plugin->onContextMenu(Message::fromRaw(*msg), builder);
		} catch (...) {
		}
	}

	bool initialized = false;
	std::unique_ptr<PluginType> plugin;
	std::string schemaJson;
	TriangleGramPluginV1 api{};
	std::vector<std::unique_ptr<MenuBuilder::Callback>> menuCallbacks;
};

}

#define TG_DECLARE_PLUGIN(PluginClass) \
	TG_PLUGIN_EXPORT const TriangleGramPluginV1 *TG_PLUGIN_CALL trianglegramPluginV1(void) { \
		return ::tg::PluginBridge<PluginClass>::descriptor(); \
	}
