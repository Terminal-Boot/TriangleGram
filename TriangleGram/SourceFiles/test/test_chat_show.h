#pragma once

#include "base/basic_types.h"
#include "data/data_msg_id.h"

#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QRect>
#include <QtCore/QString>

#include <memory>

class HistoryItem;
class QWidget;

namespace HistoryView {
class Element;
}

namespace Ui {
class ElasticScroll;
}

namespace Test {

class Runner;


struct ChatListShowTarget {
	QWidget *list = nullptr;
	FullMsgId item;
};

using ChatListShowView = not_null<const HistoryView::Element*>;

struct ChatListShowArgs {
	QString name;
	Fn<ChatListShowTarget()> resolve;
	Fn<QRect(ChatListShowView)> rect;
	Fn<bool(ChatListShowView)> ready;
	Fn<QString(ChatListShowView)> readyDetails;
	Fn<QPoint(ChatListShowView)> hover;
	Fn<QString()> skipReason;
	crl::time timeout = crl::time(10000);
};

enum class ChatListShowRefusal {
	None,
	NoList,
	NoTarget,
	NoView,
	CannotFit,
	OutOfView,
	NotReady,
	HoverOutside,
	HoverUnresolved,
};

struct ChatListShow {
	QString name;
	QPointer<QWidget> list;
	FullMsgId item;
	QString kind;
	QString listIdentity;
	QString viewIdentity;
	QString readyDetails;
	QString hoverDetails;
	QString reason;
	QRect local;
	QRect element;
	QRect rect;
	QRect viewport;
	QRect mapped;
	QRect initialRect;
	QRect initialViewport;
	QPoint hover;
	QPoint hoverLocal;
	crl::time timeout = 0;
	crl::time elapsedMs = 0;
	int scrollTop = 0;
	int scrollRequests = 0;
	int scrolls = 0;
	int generation = 0;
	int paintRequests = 0;
	int paints = 0;
	int ignoredPaints = 0;
	int readyChecks = 0;
	int readyFalse = 0;
	ChatListShowRefusal refusal = ChatListShowRefusal::None;
	bool viewShown = false;
	bool pending = false;
	bool settled = false;
	bool inView = false;
	bool painted = false;
	bool ready = false;
	bool hoverRequested = false;
	bool hoverSent = false;
	bool hovered = false;
	bool finished = false;

	[[nodiscard]] bool shown() const {
		return finished && (refusal == ChatListShowRefusal::None);
	}
};

[[nodiscard]] QString ChatListShowRefusalName(ChatListShowRefusal refusal);

[[nodiscard]] QString ChatListShowText(const ChatListShow &reading);

[[nodiscard]] std::shared_ptr<const ChatListShow> AppendShowInChatList(
	not_null<Runner*> runner,
	ChatListShowArgs args);

void AppendChatListShowSelfTest(not_null<Runner*> runner, PeerId channel);

enum class ChatListShowKind {
	None,
	History,
	Modern,
	Log,
};

[[nodiscard]] ChatListShowKind ChatListShowKindOf(not_null<QWidget*> list);

[[nodiscard]] QString ChatListShowKindName(ChatListShowKind kind);

[[nodiscard]] Ui::ElasticScroll *ChatListShowOwningScroll(
	not_null<QWidget*> list);

[[nodiscard]] QRect ChatListShowVisibleArea(not_null<QWidget*> list);

[[nodiscard]] bool ChatListShowPendingResize(not_null<QWidget*> list);

[[nodiscard]] QString ChatListShowMouseActiveText(not_null<QWidget*> list);

[[nodiscard]] QString ChatListShowViewIdentity(
	const HistoryView::Element *view);

[[nodiscard]] HistoryItem *ChatListShowItem(
	not_null<QWidget*> list,
	FullMsgId id);

[[nodiscard]] HistoryView::Element *ChatListShowOwnView(
	not_null<QWidget*> list,
	not_null<HistoryItem*> item);

[[nodiscard]] QRect ChatListShowElementRect(
	not_null<QWidget*> list,
	not_null<const HistoryView::Element*> view);

}
