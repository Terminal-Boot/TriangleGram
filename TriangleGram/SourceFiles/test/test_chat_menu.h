#pragma once

#include "data/data_msg_id.h"
#include "test/test_menu.h"

#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QRect>
#include <QtCore/QString>

class HistoryItem;
class QWidget;

namespace Test {

enum class ChatListMenuRefusal {
	None,
	NoList,
	NotAChatList,
	NoTarget,
	ForeignTarget,
	OutsideViewport,
	PendingResize,
	AmbiguousTarget,
	ListGone,
	TargetGone,
	MenuRefused,
	Unresolved,
	WrongTarget,
	ForeignMenu,
	MouseStillActive,
};

struct ChatListResolution {
	FullMsgId view;
	FullMsgId hovered;
	FullMsgId hoveredLink;
	FullMsgId exact;
	FullMsgId menuItem;
	QString viewIdentity;
	bool read = false;
	bool targetShown = false;
	bool viewOwned = false;
	bool viewIsTarget = false;
	bool mouseActive = false;
	bool activeWindow = false;
	bool pendingResize = false;
	bool gateOpen = false;
};

struct ChatListMenuReading {
	ContextMenuReading menu;
	ChatListResolution before;
	ChatListResolution afterEnter;
	ChatListResolution atBuild;
	ChatListResolution afterLeave;
	QPointer<QWidget> list;
	QString listIdentity;
	QString kind;
	QString requestedView;
	QString reason;
	FullMsgId requested;
	QPoint local;
	QRect viewport;
	ChatListMenuRefusal refusal = ChatListMenuRefusal::None;
	bool enterSent = false;
	bool leaveSent = false;
	bool menuRead = false;
	bool observed = false;
	bool listMenu = false;
	bool menuHidden = false;
	bool attributed = false;

	[[nodiscard]] bool built() const {
		return attributed && (refusal == ChatListMenuRefusal::None);
	}
};

[[nodiscard]] QString ChatListMenuRefusalName(ChatListMenuRefusal refusal);

[[nodiscard]] ChatListMenuReading OpenChatListContextMenu(
	QWidget *list,
	HistoryItem *target,
	QPoint point);

[[nodiscard]] QString ChatListMenuDetails(const ChatListMenuReading &reading);

void AppendChatListMenuSelfTest(not_null<Runner*> runner);

}
