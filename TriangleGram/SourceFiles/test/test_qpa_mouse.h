#pragma once

#include "base/basic_types.h"

#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>

#include <memory>

class QWidget;
class QWindow;

namespace Test {

class Runner;


enum class QpaMouseRefusal {
	None,
	Unsupported,
	NoTarget,
	TargetDestroyed,
	NoWindowHandle,
	WindowHidden,
	ActivePopup,
	BlockedByModal,
	BoundExpired,
};

[[nodiscard]] QString QpaMouseRefusalName(QpaMouseRefusal refusal);

enum class QpaMouseType {
	Press,
	Move,
	Release,
};

struct QpaMouseEvent {
	QpaMouseType type = QpaMouseType::Move;
	QPoint point;
	Qt::MouseButton button = Qt::NoButton;
	Qt::MouseButtons buttons = Qt::NoButton;
	Qt::KeyboardModifiers modifiers = Qt::NoModifier;
};

struct QpaMouseDelivery {
	QString receiver;
	QString grabber;
	QString reason;
	QPointF local;
	QPointF global;
	QPointF nativeLocal;
	QPointF nativeGlobal;
	Qt::MouseButtons buttons = Qt::NoButton;
	int windowEvents = 0;
	QpaMouseType type = QpaMouseType::Move;
	QpaMouseRefusal refusal = QpaMouseRefusal::None;
	bool sent = false;
	bool delivered = false;
	bool accepted = false;
	bool spontaneous = false;
	bool receiverSpontaneous = false;
	bool targetAlive = false;
};

struct QpaMouseEnd {
	QString grabber;
	QStringList hovered;
	Qt::MouseButtons held = Qt::NoButton;
	Qt::MouseButtons buttons = Qt::NoButton;
	bool releaseSent = false;
	bool buttonsCleared = false;
	bool targetAlive = false;
	bool grabReleased = false;
	bool leaveSent = false;
	bool ended = false;

	[[nodiscard]] bool clean() const {
		return ended && !buttons && grabber.isEmpty() && hovered.isEmpty();
	}
};

[[nodiscard]] QString QpaMouseDeliveryText(const QpaMouseDelivery &reading);

[[nodiscard]] QString QpaMouseEndText(const QpaMouseEnd &reading);

class QpaMouseSequence final {
public:
	explicit QpaMouseSequence(QWidget *target);
	QpaMouseSequence(const QpaMouseSequence &other) = delete;
	QpaMouseSequence &operator=(const QpaMouseSequence &other) = delete;
	~QpaMouseSequence();

	QpaMouseDelivery deliver(const QpaMouseEvent &event);
	QpaMouseEnd end();

	[[nodiscard]] Qt::MouseButtons held() const;

private:
	QPointer<QWidget> _target;
	QPointer<QWidget> _top;
	QPointer<QWindow> _window;
	QPointer<QWidget> _grabberBefore;
	QPointF _lastNativeLocal;
	QPointF _lastNativeGlobal;
	QpaMouseEnd _end;
	Qt::MouseButtons _held = Qt::NoButton;
	Qt::KeyboardModifiers _modifiers = Qt::NoModifier;
	bool _hadTarget = false;
	bool _sent = false;
	bool _open = false;

};

inline constexpr auto kQpaMouseDragBound = crl::time(3000);

struct QpaMouseDragTarget {
	QWidget *widget = nullptr;
	QPoint from;
	QPoint to;
};

struct QpaMouseDragArgs {
	QString name;
	Fn<QpaMouseDragTarget()> resolve;
	Fn<QString()> skipReason;
	int steps = 8;
	crl::time paceMs = 0;
	Qt::KeyboardModifiers modifiers = Qt::NoModifier;
	crl::time bound = kQpaMouseDragBound;
};

struct QpaMouseDrag {
	QString name;
	QString target;
	QString pressReceiver;
	QString grabber;
	QString releaseReceiver;
	QString reason;
	QPoint from;
	QPoint to;
	QpaMouseEnd end;
	crl::time bound = 0;
	crl::time paceMs = 0;
	crl::time waitedMs = 0;
	int steps = 0;
	int moves = 0;
	QpaMouseRefusal refusal = QpaMouseRefusal::None;
	bool pressed = false;
	bool qtQueueRan = false;
	bool mainQueueRan = false;
	bool released = false;
	bool aborted = false;
	bool finished = false;

	[[nodiscard]] bool delivered() const {
		return finished && (refusal == QpaMouseRefusal::None);
	}
};

[[nodiscard]] QString QpaMouseDragText(const QpaMouseDrag &reading);

[[nodiscard]] std::shared_ptr<const QpaMouseDrag> AppendQpaMouseDrag(
	not_null<Runner*> runner,
	QpaMouseDragArgs args);

void AppendQpaMouseSelfTest(not_null<Runner*> runner);

}
