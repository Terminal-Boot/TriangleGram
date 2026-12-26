#pragma once

#include "test/test_ink.h"
#include "test/test_runner.h"

#include <crl/crl_time.h>

#include <QtCore/QPointer>
#include <QtCore/QStringList>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>

#include <vector>

namespace Test {


struct ToastSubtreeReading {
	QPointer<QWidget> toast;
	QRect frame;
	QString refusal;
	QString identity;

	[[nodiscard]] bool resolved() const {
		return toast != nullptr;
	}
};

[[nodiscard]] std::vector<QWidget*> FindLiveToasts();
[[nodiscard]] QWidget *FindLiveToast();

[[nodiscard]] ToastSubtreeReading ReadToastSubtree(
	QWidget *widget,
	QRect requested = QRect());

[[nodiscard]] QImage GrabToastSubtree(
	QWidget *widget,
	QRect requested = QRect());
[[nodiscard]] bool ToastSubtreeReady(QWidget *widget);
[[nodiscard]] QString ToastSubtreeDetails(QWidget *widget);

bool CaptureToastSubtree(
	not_null<QWidget*> widget,
	const QString &name,
	QRect requested = QRect());

[[nodiscard]] QString ReadToastText(QWidget *widget);
void CheckToastReads(
	QWidget *widget,
	const QString &expected,
	const QString &what);

enum class ToastPhase {
	Unresolved,
	Unsettled,
	Shown,
	Hiding,
	Gone,
};
[[nodiscard]] QString ToastPhaseName(ToastPhase phase);

struct ToastStateReading {
	QPointer<QWidget> toast;
	ToastPhase phase = ToastPhase::Unresolved;
	bool live = false;
	bool seenShown = false;
	int settledPermille = -1;
	int readings = 0;
	QString identity;
	QString text;
	QString refusal;
};
[[nodiscard]] ToastStateReading ReadToastState(QWidget *widget);
[[nodiscard]] ToastStateReading RereadToastState(
	const ToastStateReading &previous);
[[nodiscard]] QString ToastStateDetails(const ToastStateReading &reading);

inline constexpr auto kToastGoneMargin = crl::time(500);

struct ToastGoneWait {
	ToastStateReading state;
	crl::time waited = 0;
	crl::time bound = 0;
	QStringList live;
	QString refusal;

	[[nodiscard]] bool gone() const {
		return state.phase == ToastPhase::Gone;
	}
	[[nodiscard]] bool done() const {
		return gone() || !refusal.isEmpty();
	}
};
[[nodiscard]] ToastGoneWait ReadToastGoneWait(
	const ToastStateReading &previous,
	crl::time waited,
	crl::time bound);
[[nodiscard]] QString ToastGoneWaitDetails(const ToastGoneWait &wait);

void AppendToastStateSelfTest(not_null<Runner*> runner);

enum class ToastContentState {
	Unread,
	Refused,
	Unsettled,
	NoLabels,
	NotPainted,
	PenMissing,
	Qualified,
};
[[nodiscard]] QString ToastContentStateName(ToastContentState state);

inline constexpr auto kToastContentBound = crl::time(2000);

struct ToastContentFrame {
	ToastSubtreeReading reading;
	QImage image;
	int settledPermille = 0;
	bool settled = false;
	int childrenPaintDisabled = -1;
	std::vector<QRect> labels;
	std::vector<int> labelInk;
	std::vector<InkCandidate> pens;
	std::vector<int> penPixels;
	crl::time waited = 0;
	crl::time bound = 0;
	bool expired = false;
	ToastContentState state = ToastContentState::Unread;
	QString reason;

	[[nodiscard]] bool qualified() const {
		return state == ToastContentState::Qualified;
	}
	[[nodiscard]] bool decided() const {
		return qualified() || expired;
	}
};
[[nodiscard]] ToastContentFrame ReadToastContent(
	QWidget *widget,
	std::vector<InkCandidate> pens = {},
	crl::time waited = 0,
	crl::time bound = kToastContentBound);

[[nodiscard]] QString ToastContentDetails(const ToastContentFrame &frame);
bool CaptureToastContent(
	const ToastContentFrame &accepted,
	const QString &name);

void AppendToastContentCaptureSelfTest(not_null<Runner*> runner);

void AppendToastSubtreeCaptureSelfTest(not_null<Runner*> runner);

}
