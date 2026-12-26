#pragma once

#include "base/basic_types.h"
#include "test/test_widgets.h"

#include <crl/crl_time.h>

namespace Window {
class Controller;
}

namespace Test {

class Runner;

struct MarkingReadReading {
	bool markingAsRead = false;
	bool isActive = false;
	bool isMinimized = false;
	bool isHidden = false;
	bool exposed = false;
	bool screenLocked = false;
	WindowActivation activation;
	QString refusal;
};

inline constexpr auto kNotMarkingReadBound = crl::time(3000);

[[nodiscard]] MarkingReadReading ReadMainWindowMarking(
	Window::Controller *controller);
[[nodiscard]] MarkingReadReading KeepMainWindowNotMarkingRead(
	Window::Controller *controller,
	crl::time waited = crl::time(0));
[[nodiscard]] QString MarkingReadDetails(const MarkingReadReading &reading);

void AppendMainWindowNotMarkingReadSelfTest(not_null<Runner*> runner);

}
