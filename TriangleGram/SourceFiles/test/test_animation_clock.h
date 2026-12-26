#pragma once

#include "base/basic_types.h"
#include "test/test_log.h"
#include "ui/click_handler.h"

#include <crl/crl_time.h>

#include <QtCore/QString>

#include <vector>

namespace Test {

class Runner;


struct ClockedFrame {
	int index = 0;
	crl::time requested = 0;
	crl::time tick = -1;
	crl::time reachedLo = -1;
	crl::time reachedHi = -1;
	crl::time waited = 0;
	int probeTicks = 0;
	int renderTicks = 0;
	QString gate;
	QString refusal;

	[[nodiscard]] bool taken() const;
};

struct ClockedRequest {
	QString name;
	Fn<void()> action;
	ClickHandlerPtr handler;
	ClickContext context;
	std::vector<crl::time> elapsed;
	crl::time animationEnd = 0;
	Fn<void(const ClockedFrame &frame)> render;
};

struct ClockedRun {
	crl::time actionStarted = -1;
	crl::time actionFinished = -1;
	crl::time animationEnd = 0;
	std::vector<ClockedFrame> frames;
	QString refusal;

	[[nodiscard]] int taken() const;
};

[[nodiscard]] ClockedRun RunClockedFrames(const ClockedRequest &request);

[[nodiscard]] QString ClockedFrameText(const ClockedFrame &frame);

[[nodiscard]] QString ClockedFrameText(
	const ClockedFrame &frame,
	NumberFormat format);

[[nodiscard]] QString ClockedFrameSubject(
	const QString &name,
	const ClockedFrame &frame,
	NumberFormat format);
[[nodiscard]] QString ClockedEndGateText(
	crl::time requested,
	crl::time end,
	NumberFormat format);
[[nodiscard]] QString ClockedReachedGateText(
	crl::time reachedLo,
	crl::time reachedHi,
	crl::time end,
	NumberFormat format);
[[nodiscard]] QString ClockedNoTickText(
	int probeCalls,
	crl::time sinceAction,
	crl::time waited,
	NumberFormat format);
[[nodiscard]] QString ClockedRenderTickText(
	int renderTicks,
	NumberFormat format);
[[nodiscard]] QString ClockedRequestRefusal(
	const ClockedRequest &request,
	NumberFormat format);

void AppendAnimationClockSelfTest(not_null<Runner*> runner);

}
