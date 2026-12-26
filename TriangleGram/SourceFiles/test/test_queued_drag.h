#pragma once

#include "base/basic_types.h"

#include <QtCore/QPoint>
#include <QtCore/QString>

#include <memory>

class QObject;
class QWidget;

namespace Test {

class Runner;

inline constexpr auto kQueuedStartDragBound = crl::time(3000);

struct QueuedStartDragTarget {
	QWidget *widget = nullptr;
	QPoint from;
	QPoint to;
};

struct QueuedStartDragArgs {
	QString name;
	Fn<QueuedStartDragTarget()> resolve;
	Fn<QString()> skipReason;
	int steps = 8;
	Qt::KeyboardModifiers modifiers = Qt::NoModifier;
	crl::time bound = kQueuedStartDragBound;
};

enum class QueuedStartDragRefusal {
	None,
	NoTarget,
	TargetDestroyed,
	BoundExpired,
};

struct QueuedStartDrag {
	QString name;
	QString target;
	QString reason;
	QPoint from;
	QPoint to;
	crl::time bound = 0;
	crl::time waitedMs = 0;
	int steps = 0;
	int startDragDistance = 0;
	QueuedStartDragRefusal refusal = QueuedStartDragRefusal::None;
	bool movesDelivered = false;
	bool qtQueueRan = false;
	bool mainQueueRan = false;
	bool released = false;
	bool finished = false;

	[[nodiscard]] bool delivered() const {
		return finished && (refusal == QueuedStartDragRefusal::None);
	}
};

[[nodiscard]] QString QueuedStartDragRefusalName(
	QueuedStartDragRefusal refusal);

[[nodiscard]] QString QueuedStartDragText(const QueuedStartDrag &reading);

[[nodiscard]] std::shared_ptr<const QueuedStartDrag> AppendQueuedStartDrag(
	not_null<Runner*> runner,
	QueuedStartDragArgs args);

struct QueuedWorkMarkers {
	crl::time postedAt = 0;
	bool qtQueueRan = false;
	bool mainQueueRan = false;

	[[nodiscard]] bool ran() const {
		return qtQueueRan && mainQueueRan;
	}
};

[[nodiscard]] std::shared_ptr<const QueuedWorkMarkers> PostQueuedWorkMarkers(
	not_null<QObject*> context);

void AppendQueuedStartDragSelfTest(not_null<Runner*> runner);

}
