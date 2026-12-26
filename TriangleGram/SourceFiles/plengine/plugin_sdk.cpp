#include "plengine/plugin_sdk.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "core/application.h"
#include "core/version.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "MainQueue.h"
#include "plengine/PLEMains.h"
#include "plengine/plugin_preferences.h"
#include "plengine/plugin_settings.h"
#include "styles/style_menu_icons.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>
#include <QtCore/QThread>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <algorithm>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

namespace PLEngine {
namespace {

struct RegisteredCommand {
	QString command;
	QString description;
	TriangleGramCommandCallbackV1 callback = nullptr;
	void *userData = nullptr;
};

struct RegisteredAction {
	QString title;
	TriangleGramMessageActionCallbackV1 callback = nullptr;
	void *userData = nullptr;
};

struct SdkPluginInstance {
	QString file;
	QString id;
	QString name;
	const TriangleGramPluginV1 *api = nullptr;
	TriangleGramHostV1 host{};
	TriangleGramPluginSettingsV1 settingsBridge{};
	bool hasSettingsSchema = false;
	std::vector<RegisteredCommand> commands;
	std::vector<RegisteredAction> actions;
};

std::vector<std::unique_ptr<SdkPluginInstance>> SdkPlugins;
thread_local bool InPluginSend = false;

template <size_t Size>
bool Terminated(const char (&text)[Size]) {
	return std::find(text, text + Size, '\0') != text + Size;
}

template <size_t Size>
void CopyUtf8(char (&dst)[Size], const QString &text) {
	const auto utf8 = text.toUtf8();
	const auto len = std::min<size_t>(utf8.size(), Size - 1);
	if (len > 0) {
		std::memcpy(dst, utf8.constData(), len);
	}
	dst[len] = '\0';
}

bool MainThread() {
	return QCoreApplication::instance()
		&& QThread::currentThread() == QCoreApplication::instance()->thread();
}

Window::SessionController *ActiveController() {
	if (const auto window = Core::App().activeWindow()) {
		return window->sessionController();
	}
	return nullptr;
}

Main::Session *ActiveSession() {
	if (const auto controller = ActiveController()) {
		return &controller->session();
	}
	return Core::App().maybePrimarySession();
}

uint32_t PeerKindOf(not_null<PeerData*> peer) {
	if (const auto user = peer->asUser()) {
		return user->isBot() ? TG_PEER_BOT : TG_PEER_USER;
	}
	if (peer->isChat() || peer->isMegagroup()) {
		return TG_PEER_GROUP;
	}
	if (peer->isChannel()) {
		return TG_PEER_CHANNEL;
	}
	return TG_PEER_UNKNOWN;
}

void FillPeerInfo(not_null<PeerData*> peer, TriangleGramPeerInfoV1 &out) {
	out.peer_id = peer->id.value;
	out.bare_id = peer->id.value & PeerId::kChatTypeMask;
	out.kind = PeerKindOf(peer);
	out.is_self = peer->isSelf() ? 1u : 0u;
	CopyUtf8(out.name, peer->name());
	CopyUtf8(out.username, peer->username());
}

PeerData *ResolvePeer(Main::Session *session, uint64_t peerId) {
	if (!session) {
		return nullptr;
	}
	if (peerId == 0) {
		if (const auto controller = ActiveController()) {
			return controller->activeChatCurrent().peer();
		}
		return nullptr;
	}
	if (const auto direct = session->data().peerLoaded(PeerId(peerId))) {
		return direct;
	}
	if (const auto user = session->data().userLoaded(peerId)) {
		return user;
	}
	if (const auto channel = session->data().channelLoaded(peerId)) {
		return channel;
	}
	if (const auto chat = session->data().chatLoaded(peerId)) {
		return chat;
	}
	return nullptr;
}

struct MessageSnapshot {
	TriangleGramMessageV1 raw{};
	QByteArray textUtf8;
};

MessageSnapshot BuildMessageSnapshot(not_null<HistoryItem*> item) {
	auto snap = MessageSnapshot();
	snap.raw.size = sizeof(TriangleGramMessageV1);
	const auto peer = item->history()->peer;
	const auto sender = item->from();
	snap.raw.peer_id = peer->id.value;
	snap.raw.peer_bare_id = peer->id.value & PeerId::kChatTypeMask;
	snap.raw.peer_kind = PeerKindOf(peer);
	snap.raw.message_id = item->id.bare;
	snap.raw.sender_id = sender->id.value;
	snap.raw.sender_bare_id = sender->id.value & PeerId::kChatTypeMask;
	snap.raw.reply_to_msg_id = item->replyToId().bare;
	snap.raw.date = int64_t(item->date());
	snap.raw.is_outgoing = item->out() ? 1u : 0u;
	snap.raw.is_deleted = item->isDeleted() ? 1u : 0u;
	snap.raw.is_edited = item->Get<HistoryMessageEdited>() ? 1u : 0u;
	snap.raw.has_media = item->media() ? 1u : 0u;
	CopyUtf8(snap.raw.peer_title, peer->name());
	CopyUtf8(snap.raw.sender_name, sender->name());
	CopyUtf8(snap.raw.sender_username, sender->username());
	snap.textUtf8 = item->originalText().text.toUtf8();
	snap.raw.text = snap.textUtf8.constData();
	snap.raw.text_size = uint32_t(snap.textUtf8.size());
	return snap;
}

SdkPluginInstance *AsInstance(void *handle) {
	if (!handle || !PluginAccessAllowed()) {
		return nullptr;
	}
	for (const auto &entry : SdkPlugins) {
		if (entry.get() == handle) {
			return entry.get();
		}
	}
	return nullptr;
}

QSettings PluginStore() {
	return QSettings(
		QDir::current().absoluteFilePath("tdata/plugin-preferences.ini"),
		QSettings::IniFormat);
}

QString KvKey(const QString &file, const QString &key) {
	return PluginPreferenceKey(file, "kv") + '/' + key;
}

std::optional<PluginSetting> FindSchemaItem(const QString &file, const QString &key) {
	const auto schema = PluginSettings(file);
	if (!schema.error.isEmpty()) {
		return std::nullopt;
	}
	for (const auto &item : schema.items) {
		if (item.key == key && !key.isEmpty()) {
			return item;
		}
	}
	return std::nullopt;
}

void TG_PLUGIN_CALL HostLog(void *handle, uint32_t level, const char *messageUtf8) {
	const auto inst = AsInstance(handle);
	if (!inst || !messageUtf8) {
		return;
	}
	const auto levelTag = (level == TG_LOG_ERROR)
		? "ERROR"
		: (level == TG_LOG_WARN)
		? "WARN"
		: (level == TG_LOG_DEBUG)
		? "DEBUG"
		: "INFO";
	const auto line = QString("[%1][%2] %3")
		.arg(inst->id, levelTag, QString::fromUtf8(messageUtf8));
	LOG(("PluginSDK: %1").arg(line));
	std::cout << line.toStdString() << '\n';
}

void TG_PLUGIN_CALL HostShowToast(void *handle, const char *textUtf8, uint32_t durationMs) {
	if (!AsInstance(handle) || !textUtf8) {
		return;
	}
	const auto text = QString::fromUtf8(textUtf8);
	const auto invoke = [text, durationMs] {
		if (!PluginAccessAllowed()) {
			return;
		}
		if (const auto controller = ActiveController()) {
			if (durationMs > 0) {
				controller->showToast(text, crl::time(durationMs));
			} else {
				controller->showToast(text);
			}
		}
	};
	if (MainThread()) {
		invoke();
	} else {
		AddToQueue(invoke);
	}
}

void TG_PLUGIN_CALL HostCopyToClipboard(void *handle, const char *textUtf8) {
	if (!AsInstance(handle) || !textUtf8) {
		return;
	}
	const auto text = QString::fromUtf8(textUtf8);
	const auto invoke = [text] {
		if (PluginAccessAllowed()) {
			QGuiApplication::clipboard()->setText(text);
		}
	};
	if (MainThread()) {
		invoke();
	} else {
		AddToQueue(invoke);
	}
}

int TG_PLUGIN_CALL HostOpenChat(void *handle, uint64_t peerId, int64_t messageId) {
	if (!AsInstance(handle)) {
		return 0;
	}
	const auto invoke = [peerId, messageId] {
		if (!PluginAccessAllowed()) {
			return;
		}
		const auto controller = ActiveController();
		if (!controller) {
			return;
		}
		if (const auto peer = ResolvePeer(&controller->session(), peerId)) {
			controller->showPeerHistory(
				peer,
				Window::SectionShow::Way::Forward,
				messageId > 0 ? MsgId(messageId) : ShowAtUnreadMsgId);
		}
	};
	if (MainThread()) {
		invoke();
	} else {
		AddToQueue(invoke);
	}
	return 1;
}

int TG_PLUGIN_CALL HostSendMessage(
		void *handle,
		uint64_t peerId,
		const char *textUtf8,
		int64_t replyToMsgId) {
	if (!AsInstance(handle) || !textUtf8 || !textUtf8[0]) {
		return 0;
	}
	const auto text = QString::fromUtf8(textUtf8);
	const auto invoke = [peerId, text, replyToMsgId] {
		if (!PluginAccessAllowed()) {
			return;
		}
		const auto session = ActiveSession();
		const auto peer = ResolvePeer(session, peerId);
		if (!session || !peer) {
			return;
		}
		const auto history = session->data().history(peer);
		auto action = Api::SendAction(history);
		if (replyToMsgId > 0) {
			action.replyTo.messageId = FullMsgId(peer->id, MsgId(replyToMsgId));
		}
		auto message = Api::MessageToSend(action);
		message.textWithTags = { text, {} };
		const auto prev = InPluginSend;
		InPluginSend = true;
		session->api().sendMessage(std::move(message));
		InPluginSend = prev;
	};
	if (MainThread()) {
		invoke();
	} else {
		AddToQueue(invoke);
	}
	return 1;
}

int TG_PLUGIN_CALL HostGetSelfInfo(void *handle, TriangleGramPeerInfoV1 *out) {
	if (!MainThread() || !AsInstance(handle) || !out || out->size < sizeof(TriangleGramPeerInfoV1)) {
		return 0;
	}
	const auto session = ActiveSession();
	if (!session) {
		return 0;
	}
	FillPeerInfo(session->user(), *out);
	return 1;
}

int TG_PLUGIN_CALL HostGetActiveChat(void *handle, TriangleGramPeerInfoV1 *out) {
	if (!MainThread() || !AsInstance(handle) || !out || out->size < sizeof(TriangleGramPeerInfoV1)) {
		return 0;
	}
	const auto controller = ActiveController();
	const auto peer = controller ? controller->activeChatCurrent().peer() : nullptr;
	if (!peer) {
		return 0;
	}
	FillPeerInfo(peer, *out);
	return 1;
}

int TG_PLUGIN_CALL HostGetPeerInfo(void *handle, uint64_t peerId, TriangleGramPeerInfoV1 *out) {
	if (!MainThread() || !AsInstance(handle) || !out || out->size < sizeof(TriangleGramPeerInfoV1)) {
		return 0;
	}
	const auto peer = ResolvePeer(ActiveSession(), peerId);
	if (!peer) {
		return 0;
	}
	FillPeerInfo(peer, *out);
	return 1;
}

int TG_PLUGIN_CALL HostRunOnMain(void *handle, TriangleGramMainTaskV1 fn, void *userData) {
	if (!AsInstance(handle) || !fn) {
		return 0;
	}
	AddToQueue([fn, userData] {
		if (PluginAccessAllowed()) {
			fn(userData);
		}
	});
	return 1;
}

uint32_t TG_PLUGIN_CALL HostGetDataDir(void *handle, char *buf, uint32_t bufSize) {
	const auto inst = AsInstance(handle);
	if (!inst || !buf || bufSize == 0) {
		return 0;
	}
	const auto dirPath = QDir::current().absoluteFilePath("tdata/plugin-data/" + inst->id);
	QDir().mkpath(dirPath);
	const auto utf8 = dirPath.toUtf8();
	const auto len = std::min<size_t>(utf8.size(), bufSize - 1);
	if (len > 0) {
		std::memcpy(buf, utf8.constData(), len);
	}
	buf[len] = '\0';
	return uint32_t(len);
}

int TG_PLUGIN_CALL HostGetSettingBool(void *handle, const char *key, int fallback) {
	const auto inst = AsInstance(handle);
	if (!inst || !key || !key[0]) {
		return fallback;
	}
	const auto qkey = QString::fromUtf8(key);
	if (MainThread()) {
		if (const auto item = FindSchemaItem(inst->file, qkey)) {
			const auto val = PluginSettingValue(inst->file, *item);
			return val.isBool() ? (val.toBool() ? 1 : 0) : fallback;
		}
	}
	const auto store = PluginStore();
	const auto raw = store.value(KvKey(inst->file, qkey));
	if (!raw.isValid()) {
		return fallback;
	}
	return raw.toBool() ? 1 : 0;
}

int TG_PLUGIN_CALL HostGetSettingInt(void *handle, const char *key, int fallback) {
	const auto inst = AsInstance(handle);
	if (!inst || !key || !key[0]) {
		return fallback;
	}
	const auto qkey = QString::fromUtf8(key);
	if (MainThread()) {
		if (const auto item = FindSchemaItem(inst->file, qkey)) {
			const auto val = PluginSettingValue(inst->file, *item);
			return val.isDouble() ? val.toInt(fallback) : fallback;
		}
	}
	const auto store = PluginStore();
	const auto raw = store.value(KvKey(inst->file, qkey));
	if (!raw.isValid()) {
		return fallback;
	}
	auto ok = false;
	const auto n = raw.toInt(&ok);
	return ok ? n : fallback;
}

uint32_t TG_PLUGIN_CALL HostGetSettingString(
		void *handle,
		const char *key,
		char *buf,
		uint32_t bufSize) {
	const auto inst = AsInstance(handle);
	if (!inst || !key || !key[0] || !buf || bufSize == 0) {
		if (buf && bufSize > 0) {
			buf[0] = '\0';
		}
		return 0;
	}
	const auto qkey = QString::fromUtf8(key);
	auto value = QString();
	auto found = false;
	if (MainThread()) {
		if (const auto item = FindSchemaItem(inst->file, qkey)) {
			const auto val = PluginSettingValue(inst->file, *item);
			if (val.isString()) {
				value = val.toString();
				found = true;
			}
		}
	}
	if (!found) {
		const auto store = PluginStore();
		const auto raw = store.value(KvKey(inst->file, qkey));
		if (raw.isValid()) {
			value = raw.toString();
		}
	}
	const auto utf8 = value.toUtf8();
	const auto len = std::min<size_t>(utf8.size(), bufSize - 1);
	if (len > 0) {
		std::memcpy(buf, utf8.constData(), len);
	}
	buf[len] = '\0';
	return uint32_t(len);
}

int TG_PLUGIN_CALL HostSetSettingBool(void *handle, const char *key, int value) {
	const auto inst = AsInstance(handle);
	if (!inst || !key || !key[0]) {
		return 0;
	}
	const auto qkey = QString::fromUtf8(key);
	if (MainThread() && FindSchemaItem(inst->file, qkey).has_value()) {
		return SetPluginSetting(inst->file, qkey, value != 0) ? 1 : 0;
	}
	auto store = PluginStore();
	store.setValue(KvKey(inst->file, qkey), value != 0);
	store.sync();
	return store.status() == QSettings::NoError ? 1 : 0;
}

int TG_PLUGIN_CALL HostSetSettingInt(void *handle, const char *key, int value) {
	const auto inst = AsInstance(handle);
	if (!inst || !key || !key[0]) {
		return 0;
	}
	const auto qkey = QString::fromUtf8(key);
	if (MainThread() && FindSchemaItem(inst->file, qkey).has_value()) {
		return SetPluginSetting(inst->file, qkey, value) ? 1 : 0;
	}
	auto store = PluginStore();
	store.setValue(KvKey(inst->file, qkey), value);
	store.sync();
	return store.status() == QSettings::NoError ? 1 : 0;
}

int TG_PLUGIN_CALL HostSetSettingString(void *handle, const char *key, const char *value) {
	const auto inst = AsInstance(handle);
	if (!inst || !key || !key[0] || !value) {
		return 0;
	}
	const auto qkey = QString::fromUtf8(key);
	const auto qval = QString::fromUtf8(value);
	if (MainThread() && FindSchemaItem(inst->file, qkey).has_value()) {
		return SetPluginSetting(inst->file, qkey, qval) ? 1 : 0;
	}
	auto store = PluginStore();
	store.setValue(KvKey(inst->file, qkey), qval);
	store.sync();
	return store.status() == QSettings::NoError ? 1 : 0;
}

int TG_PLUGIN_CALL HostRegisterCommand(
		void *handle,
		const char *command,
		const char *description,
		TriangleGramCommandCallbackV1 callback,
		void *userData) {
	const auto inst = AsInstance(handle);
	if (!MainThread() || !inst || !command || !command[0] || !callback) {
		return 0;
	}
	auto cmd = QString::fromUtf8(command).trimmed();
	if (cmd.isEmpty() || cmd.contains(' ') || cmd.size() > 64) {
		return 0;
	}
	if (!cmd.startsWith('.') && !cmd.startsWith('/') && !cmd.startsWith('!')) {
		cmd.prepend('.');
	}
	inst->commands.push_back({
		.command = cmd,
		.description = description ? QString::fromUtf8(description) : QString(),
		.callback = callback,
		.userData = userData,
	});
	return 1;
}

int TG_PLUGIN_CALL HostRegisterMessageAction(
		void *handle,
		const char *titleUtf8,
		TriangleGramMessageActionCallbackV1 callback,
		void *userData) {
	const auto inst = AsInstance(handle);
	if (!MainThread() || !inst || !titleUtf8 || !titleUtf8[0] || !callback) {
		return 0;
	}
	inst->actions.push_back({
		.title = QString::fromUtf8(titleUtf8),
		.callback = callback,
		.userData = userData,
	});
	return 1;
}

struct DynamicMenuContext {
	not_null<Ui::PopupMenu*> menu;
	std::shared_ptr<MessageSnapshot> snapshot;
};

int TG_PLUGIN_CALL AddDynamicMenuItem(
		void *ctx,
		const char *titleUtf8,
		TriangleGramMessageActionCallbackV1 onClick,
		void *userData) {
	auto *menuCtx = static_cast<DynamicMenuContext*>(ctx);
	if (!menuCtx || !titleUtf8 || !titleUtf8[0] || !onClick) {
		return 0;
	}
	const auto snapshot = menuCtx->snapshot;
	menuCtx->menu->addAction(
		QString::fromUtf8(titleUtf8),
		[snapshot, onClick, userData] {
			if (PluginAccessAllowed()) {
				onClick(&snapshot->raw, userData);
			}
		},
		&st::menuIconExperimental);
	return 1;
}

}

bool RegisterSdkPlugin(
		const QString &file,
		const TriangleGramPluginV1 *api,
		PluginData &outData) {
	if (!MainThread() || !PluginAccessAllowed() || !api
		|| api->size < sizeof(TriangleGramPluginV1)
		|| api->version != TG_PLUGIN_API_VERSION
		|| !Terminated(api->id) || !api->id[0]
		|| !Terminated(api->name) || !api->name[0]
		|| !Terminated(api->author)
		|| !Terminated(api->version_str)
		|| !Terminated(api->description)) {
		return false;
	}
	if (api->min_client_version > 0 && AppVersion < api->min_client_version) {
		return false;
	}
	const auto idStr = std::string(api->id);
	for (const auto ch : idStr) {
		const auto valid = (ch >= 'a' && ch <= 'z')
			|| (ch >= 'A' && ch <= 'Z')
			|| (ch >= '0' && ch <= '9')
			|| ch == '_' || ch == '-' || ch == '.';
		if (!valid) {
			return false;
		}
	}
	const auto qid = QString::fromStdString(idStr);
	for (const auto &existing : SdkPlugins) {
		if (existing->id.compare(qid, Qt::CaseInsensitive) == 0) {
			return false;
		}
	}

	auto inst = std::make_unique<SdkPluginInstance>();
	inst->file = file;
	inst->id = qid;
	inst->name = QString::fromUtf8(api->name);
	inst->api = api;

	if (api->settings_schema && api->settings_schema_size > 0) {
		inst->settingsBridge.size = sizeof(TriangleGramPluginSettingsV1);
		inst->settingsBridge.version = 1;
		inst->settingsBridge.schema = api->settings_schema;
		inst->settingsBridge.schema_size = api->settings_schema_size;
		inst->settingsBridge.changed = api->on_settings_changed;
		if (!RegisterPluginSettings(file, &inst->settingsBridge, AppVersion)) {
			return false;
		}
		inst->hasSettingsSchema = true;
	}

	inst->host.size = sizeof(TriangleGramHostV1);
	inst->host.version = TG_PLUGIN_API_VERSION;
	inst->host.client_version = AppVersion;
	inst->host.plugin_handle = inst.get();
	inst->host.log = &HostLog;
	inst->host.show_toast = &HostShowToast;
	inst->host.copy_to_clipboard = &HostCopyToClipboard;
	inst->host.open_chat = &HostOpenChat;
	inst->host.send_message = &HostSendMessage;
	inst->host.get_self_info = &HostGetSelfInfo;
	inst->host.get_active_chat = &HostGetActiveChat;
	inst->host.get_peer_info = &HostGetPeerInfo;
	inst->host.run_on_main = &HostRunOnMain;
	inst->host.get_data_dir = &HostGetDataDir;
	inst->host.get_setting_bool = &HostGetSettingBool;
	inst->host.get_setting_int = &HostGetSettingInt;
	inst->host.get_setting_string = &HostGetSettingString;
	inst->host.set_setting_bool = &HostSetSettingBool;
	inst->host.set_setting_int = &HostSetSettingInt;
	inst->host.set_setting_string = &HostSetSettingString;
	inst->host.register_command = &HostRegisterCommand;
	inst->host.register_message_action = &HostRegisterMessageAction;

	auto *rawPtr = inst.get();
	SdkPlugins.push_back(std::move(inst));

	if (api->on_load && api->on_load(&rawPtr->host) == 0) {
		SdkPlugins.pop_back();
		return false;
	}
	if (rawPtr->hasSettingsSchema) {
		ActivatePluginSettings(file);
	}

	outData = PluginData();
	outData.name = api->name;
	outData.description = api->description;
	outData.modulePath = file.toStdString();
	outData.usesHooks = true;
	auto hooks = QStringList();
	hooks.push_back(QString::fromUtf8("TriangleGram Plugin SDK v1"));
	if (!rawPtr->commands.empty()) {
		auto cmds = QStringList();
		for (const auto &c : rawPtr->commands) {
			cmds.push_back(c.command);
		}
		hooks.push_back(QString::fromUtf8("Команды: %1").arg(cmds.join(", ")));
	}
	if (!rawPtr->actions.empty() || api->on_context_menu) {
		hooks.push_back(QString::fromUtf8("Контекстное меню сообщений"));
	}
	if (api->on_outgoing_message) {
		hooks.push_back(QString::fromUtf8("Исходящие сообщения"));
	}
	if (api->on_incoming_message) {
		hooks.push_back(QString::fromUtf8("Входящие сообщения"));
	}
	if (api->on_filter_message) {
		hooks.push_back(QString::fromUtf8("Фильтрация сообщений"));
	}
	if (api->on_exclude_deleted) {
		hooks.push_back(QString::fromUtf8("Исключение из удалённых"));
	}
	outData.hooksList = hooks.join('\n').toStdString();
	return true;
}

void RevokeSdkPlugins() {
	if (!MainThread()) {
		return;
	}
	auto active = std::move(SdkPlugins);
	SdkPlugins.clear();
	for (const auto &inst : active) {
		if (inst->api && inst->api->on_unload) {
			inst->api->on_unload();
		}
	}
}

bool DispatchSdkOutgoingMessage(
		not_null<History*> history,
		MsgId replyToId,
		QString &text) {
	if (!PluginAccessAllowed() || SdkPlugins.empty() || InPluginSend) {
		return true;
	}
	const auto peer = history->peer;
	const auto trimmed = text.trimmed();
	if (!trimmed.isEmpty()) {
		auto splitIdx = -1;
		for (auto i = 0; i < trimmed.size(); ++i) {
			if (trimmed[i].isSpace()) {
				splitIdx = i;
				break;
			}
		}
		const auto head = (splitIdx >= 0) ? trimmed.left(splitIdx) : trimmed;
		const auto args = (splitIdx >= 0) ? trimmed.mid(splitIdx + 1).trimmed() : QString();
		for (const auto &inst : SdkPlugins) {
			for (const auto &cmd : inst->commands) {
				if (head.compare(cmd.command, Qt::CaseInsensitive) != 0) {
					continue;
				}
				const auto cmdUtf8 = cmd.command.toUtf8();
				const auto argsUtf8 = args.toUtf8();
				const auto rawUtf8 = text.toUtf8();
				auto ctx = TriangleGramCommandContextV1{};
				ctx.size = sizeof(ctx);
				ctx.peer_id = peer->id.value;
				ctx.peer_bare_id = peer->id.value & PeerId::kChatTypeMask;
				ctx.peer_kind = PeerKindOf(peer);
				ctx.reply_to_msg_id = replyToId.bare;
				ctx.command = cmdUtf8.constData();
				ctx.args = argsUtf8.constData();
				ctx.raw_text = rawUtf8.constData();

				std::vector<char> outBuf(32768, '\0');
				auto replaceOut = TriangleGramTextBufferV1{
					sizeof(TriangleGramTextBufferV1),
					outBuf.data(),
					uint32_t(outBuf.size()),
					0,
				};
				const auto res = cmd.callback(&ctx, &replaceOut, cmd.userData);
				if (res == TG_COMMAND_HANDLED) {
					return false;
				}
				if (res == TG_COMMAND_REPLACE) {
					text = QString::fromUtf8(
						outBuf.data(),
						int(std::min<uint32_t>(replaceOut.written, uint32_t(outBuf.size() - 1))));
					break;
				}
			}
		}
	}

	for (const auto &inst : SdkPlugins) {
		if (!inst->api || !inst->api->on_outgoing_message) {
			continue;
		}
		const auto utf8 = text.toUtf8();
		auto msg = TriangleGramOutgoingMessageV1{};
		msg.size = sizeof(msg);
		msg.peer_id = peer->id.value;
		msg.peer_bare_id = peer->id.value & PeerId::kChatTypeMask;
		msg.peer_kind = PeerKindOf(peer);
		msg.reply_to_msg_id = replyToId.bare;
		msg.text = utf8.constData();
		msg.text_size = uint32_t(utf8.size());

		std::vector<char> outBuf(32768, '\0');
		auto replaceOut = TriangleGramTextBufferV1{
			sizeof(TriangleGramTextBufferV1),
			outBuf.data(),
			uint32_t(outBuf.size()),
			0,
		};
		const auto decision = inst->api->on_outgoing_message(&msg, &replaceOut);
		if (decision == TG_OUTGOING_BLOCK) {
			return false;
		}
		if (decision == TG_OUTGOING_REPLACE) {
			text = QString::fromUtf8(
				outBuf.data(),
				int(std::min<uint32_t>(replaceOut.written, uint32_t(outBuf.size() - 1))));
		}
	}
	return true;
}

void DispatchSdkIncomingMessage(not_null<HistoryItem*> item) {
	if (!PluginAccessAllowed() || SdkPlugins.empty()) {
		return;
	}
	auto hasListener = false;
	for (const auto &inst : SdkPlugins) {
		if (inst->api && inst->api->on_incoming_message) {
			hasListener = true;
			break;
		}
	}
	if (!hasListener) {
		return;
	}
	const auto snap = BuildMessageSnapshot(item);
	for (const auto &inst : SdkPlugins) {
		if (inst->api && inst->api->on_incoming_message) {
			inst->api->on_incoming_message(&snap.raw);
		}
	}
}

FilteredState DispatchSdkFilterMessage(not_null<HistoryItem*> item) {
	if (!PluginAccessAllowed() || SdkPlugins.empty()) {
		return FilteredState::NoMatch;
	}
	auto hasListener = false;
	for (const auto &inst : SdkPlugins) {
		if (inst->api && inst->api->on_filter_message) {
			hasListener = true;
			break;
		}
	}
	if (!hasListener) {
		return FilteredState::NoMatch;
	}
	const auto snap = BuildMessageSnapshot(item);
	for (const auto &inst : SdkPlugins) {
		if (!inst->api || !inst->api->on_filter_message) {
			continue;
		}
		const auto decision = inst->api->on_filter_message(&snap.raw);
		if (decision == TG_FILTER_HIDE) {
			return FilteredState::Filtered;
		}
		if (decision == TG_FILTER_ALLOW) {
			return FilteredState::RejectFurtherFiltering;
		}
	}
	return FilteredState::NoMatch;
}

bool DispatchSdkExcludeDeleted(not_null<HistoryItem*> item) {
	if (!PluginAccessAllowed() || SdkPlugins.empty()) {
		return false;
	}
	auto hasListener = false;
	for (const auto &inst : SdkPlugins) {
		if (inst->api && inst->api->on_exclude_deleted) {
			hasListener = true;
			break;
		}
	}
	if (!hasListener) {
		return false;
	}
	const auto snap = BuildMessageSnapshot(item);
	for (const auto &inst : SdkPlugins) {
		if (inst->api && inst->api->on_exclude_deleted
			&& inst->api->on_exclude_deleted(&snap.raw) != 0) {
			return true;
		}
	}
	return false;
}

void DispatchSdkContextMenu(
		not_null<Ui::PopupMenu*> menu,
		HistoryItem *item) {
	if (!PluginAccessAllowed() || SdkPlugins.empty() || !item) {
		return;
	}
	auto hasMenu = false;
	for (const auto &inst : SdkPlugins) {
		if (!inst->actions.empty() || (inst->api && inst->api->on_context_menu)) {
			hasMenu = true;
			break;
		}
	}
	if (!hasMenu) {
		return;
	}
	const auto snapshot = std::make_shared<MessageSnapshot>(BuildMessageSnapshot(item));
	for (const auto &inst : SdkPlugins) {
		for (const auto &action : inst->actions) {
			const auto cb = action.callback;
			const auto userData = action.userData;
			menu->addAction(
				action.title,
				[snapshot, cb, userData] {
					if (PluginAccessAllowed()) {
						cb(&snapshot->raw, userData);
					}
				},
				&st::menuIconExperimental);
		}
		if (inst->api && inst->api->on_context_menu) {
			auto dynCtx = DynamicMenuContext{ menu, snapshot };
			auto builder = TriangleGramMenuBuilderV1{
				sizeof(TriangleGramMenuBuilderV1),
				&dynCtx,
				&AddDynamicMenuItem,
			};
			inst->api->on_context_menu(&snapshot->raw, &builder);
		}
	}
}

}
