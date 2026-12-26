#pragma once

#include "test/test_runner.h"

#include <QtCore/QPointer>
#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QContextMenuEvent>

namespace Test {

struct PopupMenuReading {
	bool isMenu = false;
	bool visible = false;
	bool transparent = false;
	bool showingContent = false;
	int width = 0;
	int height = 0;
	int actions = 0;
	QString identity;
};

[[nodiscard]] PopupMenuReading ReadPopupMenu(QWidget *widget);

[[nodiscard]] bool PopupMenuReady(QWidget *widget);

[[nodiscard]] QString PopupMenuDetails(QWidget *widget);

void CapturePopupMenu(
	not_null<Runner*> runner,
	const QString &name,
	Fn<QWidget*()> resolve,
	Fn<void()> open = {},
	Fn<void(QWidget*, const QImage &)> inspect = {},
	crl::time timeout = kDefaultStageTimeout,
	Fn<QString()> skipReason = {});

void AppendPopupMenuCaptureSelfTest(not_null<Runner*> runner);

enum class ContextMenuRefusal {
	None,
	ReceiverGone,
	NoMenu,
	SeveralMenus,
};

struct ContextMenuLifecycle {
	QRect geometry;
	QString activePopup;
	QString appState;
	QString activeWindow;
	QString focusWindow;
	int actions = 0;
	bool alive = false;
	bool visible = false;
	bool hidden = false;
	bool ready = false;
};

struct ContextMenuReading {
	QPointer<QWidget> receiverWidget;
	QPointer<QWidget> menu;
	QPointer<QWidget> parent;
	QString receiver;
	QString identity;
	QString parentIdentity;
	QStringList freshMenus;
	QStringList texts;
	ContextMenuLifecycle atBuild;
	ContextMenuLifecycle afterSettle;
	QString reason;
	QPoint local;
	QPoint global;
	QContextMenuEvent::Reason eventReason = QContextMenuEvent::Mouse;
	ContextMenuRefusal refusal = ContextMenuRefusal::None;
	int menusBefore = 0;
	int menusAfter = 0;
	int fresh = 0;
	int reshown = 0;
	int actions = 0;
	int separators = 0;
	bool receiverEnabled = false;
	bool receiverVisible = false;
	bool delivered = false;
	bool accepted = false;
	bool receiverAlive = false;
	bool parentIsReceiver = false;

	[[nodiscard]] bool built() const {
		return (refusal == ContextMenuRefusal::None);
	}
};

[[nodiscard]] QString ContextMenuRefusalName(ContextMenuRefusal refusal);

[[nodiscard]] ContextMenuReading OpenContextMenu(
	QWidget *receiver,
	QPoint point,
	QContextMenuEvent::Reason reason = QContextMenuEvent::Mouse,
	Fn<void()> observeAtBuild = {});

[[nodiscard]] ContextMenuLifecycle ReadContextMenuLifecycle(
	const ContextMenuReading &reading);
[[nodiscard]] QString ContextMenuLifecycleText(
	const ContextMenuLifecycle &lifecycle);

[[nodiscard]] QString ContextMenuDetails(const ContextMenuReading &reading);

enum class MenuTriggerRefusal {
	None,
	MenuGone,
	NoSuchAction,
	SeveralActions,
	ActionDisabled,
	SubmenuEntry,
};

struct MenuTrigger {
	QString text;
	ContextMenuLifecycle after;
	QString reason;
	MenuTriggerRefusal refusal = MenuTriggerRefusal::None;
	int matches = 0;
	bool triggered = false;
	bool actionAlive = false;
};

[[nodiscard]] QString MenuTriggerRefusalName(MenuTriggerRefusal refusal);
[[nodiscard]] MenuTrigger TriggerContextMenuAction(
	const ContextMenuReading &reading,
	const QString &text);
[[nodiscard]] QString MenuTriggerDetails(const MenuTrigger &trigger);

enum class MenuItemRefusal {
	None,
	MenuGone,
	MenuReplaced,
	NoSuchItem,
	SeveralItems,
	ItemDisabled,
	ItemGone,
	ItemStale,
	NotSelected,
};

struct MenuItemReading {
	QPointer<QWidget> popup;
	QPointer<QWidget> menu;
	QPointer<QWidget> item;
	QPointer<QObject> action;
	QString name;
	QStringList names;
	QString reason;
	MenuItemRefusal refusal = MenuItemRefusal::None;
	int matches = 0;

	[[nodiscard]] bool found() const {
		return (refusal == MenuItemRefusal::None);
	}
};

struct MenuItemActivation {
	QString name;
	QString reason;
	MenuItemRefusal refusal = MenuItemRefusal::None;
	int steps = 0;
	int bound = 0;
	bool returnSent = false;

	[[nodiscard]] bool activated() const {
		return returnSent && (refusal == MenuItemRefusal::None);
	}
};

[[nodiscard]] QString MenuItemRefusalName(MenuItemRefusal refusal);
[[nodiscard]] MenuItemReading ReadMenuItem(
	QWidget *popup,
	const QString &accessibleName);
[[nodiscard]] MenuItemActivation ActivateMenuItem(
	const MenuItemReading &reading);
[[nodiscard]] QString MenuItemReadingDetails(const MenuItemReading &reading);
[[nodiscard]] QString MenuItemActivationDetails(
	const MenuItemActivation &activation);

void AppendContextMenuReaderSelfTest(not_null<Runner*> runner);

void AppendMenuItemActivationSelfTest(not_null<Runner*> runner);

}
