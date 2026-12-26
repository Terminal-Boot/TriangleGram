#pragma once


#include "base/weak_ptr.h"
#include "test/test_runner.h"
#include "window/window_separate_id.h"

#include <QtCore/QString>

namespace Main {
class Session;
}

namespace Window {
class Controller;
class SessionController;
}

namespace Test {


using ControllerHandle = base::weak_ptr<const base::has_weak_ptr>;

struct ControllerRequest {
	ControllerHandle account;
	ControllerHandle session;
	ControllerHandle window;
	bool exactWindow = false;
};

[[nodiscard]] ControllerRequest ExactController(Main::Session *session);
[[nodiscard]] ControllerRequest ExactController(
	Main::Session *session,
	const base::weak_ptr<Window::Controller> &window);

struct ControllerEntry {
	ControllerHandle window;
	ControllerHandle account;
	ControllerHandle session;
	ControllerHandle controller;
	ControllerHandle shownSession;
	base::weak_ptr<Window::SessionController> target;
	Window::SeparateType type = Window::SeparateType::Primary;
	int accountIndex = -1;
	int activation = -1;
	bool test = false;
	bool visible = false;
	bool minimized = false;
	bool sized = false;
	bool locked = false;
	bool activePrimary = false;
};

enum class ControllerRefusal {
	None,
	NotEvaluated,
	NoSession,
	DestroyedWindow,
	WrongWindow,
	WrongAccount,
	NoRegisteredWindow,
	WrongSession,
	NonTest,
	Unready,
	Locked,
	Hidden,
	ReplacedWindow,
	ReplacedSession,
};

[[nodiscard]] QString ControllerRefusalName(ControllerRefusal refusal);

struct ControllerReading {
	ControllerRequest request;
	ControllerEntry entry;
	ControllerRefusal refusal = ControllerRefusal::NotEvaluated;
	int registered = 0;
	int accountWindows = 0;
	int activationSize = 0;
	bool dispatched = false;

	[[nodiscard]] bool accepted() const;
	[[nodiscard]] Window::SessionController *controller() const;
};

[[nodiscard]] ControllerReading ResolveController(
	const ControllerRequest &request);

[[nodiscard]] QString ControllerReadingText(const ControllerReading &reading);

void ActOnController(
	not_null<Runner*> runner,
	const QString &name,
	Fn<ControllerRequest()> request,
	Fn<void(not_null<Window::SessionController*>)> action,
	crl::time timeout = kDefaultStageTimeout);

void AppendControllerReadySelfTest(not_null<Runner*> runner);

}
