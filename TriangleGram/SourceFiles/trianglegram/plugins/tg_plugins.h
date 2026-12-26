#pragma once

#include "ui/text/text_entity.h"

#include <QtCore/QJsonValue>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>

class History;
class HistoryItem;
class PeerData;
class QImage;
class QPoint;

namespace Ui {
class PopupMenu;
}

namespace TgPlugins::Plugins {

inline constexpr auto kSdkVersion = "1.4.6.5";

struct MessageMotionConfig {
	bool enabled = false;
	int inStyle = 0;
	int inSpeed = 1;
	int outStyle = 0;
	int outSpeed = 1;
	int scrollStyle = 0;
	int scrollSpeed = 1;
	bool cascade = true;
};

struct TextAnimationConfig {
	bool enabled = false;
	int duration = 300;
	int easing = 0;
	bool blur = true;
	bool slide = true;
	bool scale = false;
	bool rotate = false;
	bool ghosts = true;
	bool particles = true;
	int style = 0;
	int amount = 5;
	bool burst = true;
	bool caret = true;
	int caretSpeed = 25;
	bool blink = true;
	bool liquid = false;
	bool selection = true;
	int caretShape = 0;
	int caretColor = 0;
	bool trail = false;
};

enum class SendStrategy {
	Default,
	Cancel,
	Modify,
};

struct SendResult {
	SendStrategy strategy = SendStrategy::Default;
	QString text;
	EntitiesInText entities;
	bool quote = false;
};

struct MenuItem {
	QString id;
	QString text;
};

void Start();
bool EnsureStarted();
void Shutdown();
int ExportAll(const QString &folder);

[[nodiscard]] bool Available();
[[nodiscard]] bool IsPluginFile(const QString &path);
[[nodiscard]] bool Started();
[[nodiscard]] QJsonArray ProfileRows(
	int64 dialogId,
	const QString &phone,
	const QString &username,
	const QString &bio);
[[nodiscard]] QString RuntimeError();

[[nodiscard]] QJsonValue Call(
	const QString &method,
	const QJsonObject &args = QJsonObject());

QJsonValue SandboxQuery(
	const QString &method,
	const QString &first,
	const QString &second = QString(),
	const QString &third = QString(),
	const QStringList &paths = QStringList());

[[nodiscard]] bool Bypassing();
[[nodiscard]] SendResult OnSendMessage(
	not_null<History*> history,
	const QString &text,
	MsgId replyTo);

[[nodiscard]] std::vector<MenuItem> MenuItems(const QString &type);
void ClickMenuItem(const QString &id, QJsonObject context);

void NotifyNewMessage(not_null<HistoryItem*> item);
void NotifyMessageRemoved(not_null<HistoryItem*> item);
void NotifyAppEvent(const QString &name);
void NotifyScreen(const QString &screen, int64 dialogId);
[[nodiscard]] bool InterceptLocalUrl(const QString &url);
[[nodiscard]] bool InterceptUrl(const QString &url);
[[nodiscard]] bool InterceptFileOpen(const QString &path, HistoryItem *item);
[[nodiscard]] bool HasUiHook(const QString &kind);
[[nodiscard]] int UiHookGeneration();
void NotifyPlayerShown(bool shown);
void RegisterComposeField(
	QObject *guard,
	Fn<QString()> get,
	Fn<void(const QString&, bool)> set);
[[nodiscard]] std::vector<std::pair<int, QString>> PlayerMenuItems();
void PlayerMenuClick(int id);
[[nodiscard]] std::optional<QString> UiHookText(
	const QString &kind,
	HistoryItem *item,
	PeerData *peer,
	const QString &text);
[[nodiscard]] bool InterceptClientEvent(
	const QString &kind,
	HistoryItem *item,
	QJsonObject args = QJsonObject());
void FillSendMenuExtra(not_null<Ui::PopupMenu*> menu);

[[nodiscard]] int64 DialogId(not_null<PeerData*> peer);
[[nodiscard]] bool IsTrustedSource(not_null<PeerData*> peer);

[[nodiscard]] int MaxSelectedItemsLimit(int defaultLimit);
[[nodiscard]] int ScaleSelectScroll(int delta);
void ResetSelectScroll();
[[nodiscard]] bool HasMessageMotion();
[[nodiscard]] MessageMotionConfig GetMessageMotionConfig();
[[nodiscard]] bool HasTextAnimation();
[[nodiscard]] TextAnimationConfig GetTextAnimationConfig();
[[nodiscard]] bool MediaDurationSortEnabled();
[[nodiscard]] int MediaDurationSortMode();
void SetMediaDurationSortMode(int mode);
[[nodiscard]] std::pair<QString, QString> MediaDurationSortLabels();
[[nodiscard]] rpl::producer<> mediaDurationSortChanges();
[[nodiscard]] bool HasMediaGlow();
void NotifyMediaViewerImage(const QImage &image, bool isVideo, int viewWidth, int viewHeight);
void NotifyMediaViewerClose();
void NotifyUiAction(const QString &action, const QPoint &globalPos = QPoint());

[[nodiscard]] rpl::producer<> listChanges();
[[nodiscard]] rpl::producer<QString> settingsChanges();
void notifyListChanged();

}
