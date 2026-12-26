#pragma once

#include "base/basic_types.h"

#include <QtCore/QEvent>
#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QEventPoint>
#include <QtGui/QInputDevice>

#include <optional>
#include <vector>

class QPointingDevice;
class QWidget;
class QWindow;

namespace Test {

class Runner;

enum class TouchDeviceKind {
	Screen,
	Pad,
};

[[nodiscard]] const QPointingDevice *HarnessTouchDevice(TouchDeviceKind kind);

[[nodiscard]] bool IsHarnessTouchDevice(const QInputDevice *device);

struct TouchContact {
	int id = 0;
	QEventPoint::State state = QEventPoint::State::Unknown;
	std::optional<QPointF> position;
};

struct TouchEventPoint {
	int id = 0;
	QEventPoint::State state = QEventPoint::State::Unknown;
	QPointF position;
	QPointF globalPosition;
};

struct TouchEventRow {
	QPointer<QObject> receiver;
	QString label;
	QPointer<const QInputDevice> device;
	QString deviceName;
	std::vector<TouchEventPoint> points;
	QPointF position;
	QPointF globalPosition;
	QEvent::Type type = QEvent::None;
	Qt::MouseEventSource source = Qt::MouseEventNotSynthesized;
	Qt::MouseButton button = Qt::NoButton;
	Qt::MouseButtons buttons = Qt::NoButton;
	int climb = 0;
	bool window = false;
	bool spontaneous = false;
};

struct TouchFrame {
	std::vector<TouchEventPoint> sent;
	std::vector<TouchEventRow> rows;
	std::vector<TouchEventRow> cleanupRows;
	QStringList left;
	QString refusal;
	QString reason;
	bool cancel = false;
	bool submitted = false;
	bool cleanupCancel = false;
	bool targetAlive = false;
	bool windowAlive = false;
};

enum class TouchOwnerStatus {
	None,
	Accepted,
	Refused,
	Ambiguous,
};

struct TouchOwner {
	QPointer<QWidget> widget;
	QString label;
	TouchOwnerStatus status = TouchOwnerStatus::None;
	int frame = -1;
};

class TouchSequence final {
public:
	explicit TouchSequence(
		not_null<QWidget*> target,
		TouchDeviceKind kind = TouchDeviceKind::Screen);
	TouchSequence(const TouchSequence &other) = delete;
	TouchSequence &operator=(const TouchSequence &other) = delete;

	TouchFrame send(const std::vector<TouchContact> &changes);
	TouchFrame cancel();

	[[nodiscard]] const std::vector<TouchFrame> &frames() const;
	[[nodiscard]] const TouchOwner &owner() const;
	[[nodiscard]] bool finished() const;
	[[nodiscard]] bool stopped() const;

private:
	struct DownContact {
		int id = 0;
		QPointF global;
	};

	[[nodiscard]] bool ready(TouchFrame &frame);
	[[nodiscard]] QString invalid(
		const std::vector<TouchContact> &changes) const;
	[[nodiscard]] QWindow *bindWindow();
	void fillSent(
		TouchFrame &frame,
		const std::vector<TouchContact> &changes) const;
	void submit(
		TouchFrame &frame,
		Fn<bool(not_null<QWindow*>)> dispatch);
	void applySent(const std::vector<TouchEventPoint> &sent);
	void trackPress(const std::vector<TouchEventRow> &rows);
	void conclude(TouchFrame &frame);
	void readAlive(TouchFrame &frame) const;
	void latchLoss(TouchFrame &frame);
	void releasePress(TouchFrame &frame);
	void releaseHover(TouchFrame &frame);
	TouchFrame record(TouchFrame &&frame);

	const QPointer<QWidget> _target;
	const QPointingDevice *_device = nullptr;
	QPointer<QWindow> _window;
	std::vector<DownContact> _down;
	std::vector<TouchFrame> _frames;
	TouchOwner _owner;
	int _climbs = 0;
	bool _windowBound = false;
	bool _finished = false;
	bool _stopped = false;
	bool _pressHeld = false;
	bool _hoverReleased = false;

};

[[nodiscard]] QString TouchFrameDetails(const TouchFrame &frame);

void AppendTouchSelfTest(not_null<Runner*> runner);

}
