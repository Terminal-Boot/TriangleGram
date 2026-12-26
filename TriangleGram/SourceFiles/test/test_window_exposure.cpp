#if defined _DEBUG || defined TDESKTOP_RELEASE_TEST_HARNESS

#include "test/test_window_exposure.h"

#include "base/event_filter.h"
#include "base/unique_qptr.h"
#include "test/test_capture.h"
#include "test/test_console_lock.h"
#include "test/test_log.h"
#include "test/test_runner.h"
#include "ui/widgets/separate_panel.h"
#include "ui/rp_widget.h"

#include <QtGui/QGuiApplication>
#include <QtGui/QPainter>
#include <QtGui/QScreen>

#include <array>

#include "styles/palette.h"
#include "styles/style_layers.h"

namespace Test {
namespace {

#ifdef Q_OS_MAC
constexpr auto kStacking = true;
#else
constexpr auto kStacking = false;
#endif

[[nodiscard]] bool StayOnTop(QWindow *window) {
	return window && (window->flags() & Qt::WindowStaysOnTopHint);
}

[[nodiscard]] QString ApplicationStateName(Qt::ApplicationState state) {
	switch (state) {
	case Qt::ApplicationSuspended: return u"suspended"_q;
	case Qt::ApplicationHidden: return u"hidden"_q;
	case Qt::ApplicationInactive: return u"inactive"_q;
	case Qt::ApplicationActive: return u"active"_q;
	}
	Unexpected("State in Test::ApplicationStateName.");
}

[[nodiscard]] QString WindowIdentity(QWindow *window) {
	if (!window) {
		return u"none"_q;
	}
	const auto name = window->objectName();
	return u"%1 %2"_q.arg(
		(name.isEmpty()
			? QString::fromLatin1(window->metaObject()->className())
			: name),
		RectText(window->geometry()));
}

[[nodiscard]] WindowExposure ReadGlobal() {
	auto result = WindowExposure();
	result.applicationState = QGuiApplication::applicationState();
	result.focusWindow = QGuiApplication::focusWindow();
	result.focusIdentity = WindowIdentity(result.focusWindow.data());
	return result;
}

}

WindowExposure ReadWindowExposure(QWidget *widget) {
	auto result = ReadGlobal();
	if (!widget) {
		result.refusal = u"null-widget: no widget was given"_q;
		return result;
	}
	const auto top = widget->window();
	const auto handle = top->windowHandle();
	result.identity = WidgetDescription(top);
	if (handle) {
		result.identity += u" frame="_q + RectText(handle->frameGeometry());
		result.window = handle;
		result.exposed = handle->isExposed();
		result.active = handle->isActive();
		result.stayOnTop = StayOnTop(handle);
	}
	if (top->isMinimized()
		|| (handle && (handle->windowStates() & Qt::WindowMinimized))) {
		result.refusal = u"minimized: stacking cannot expose a minimized "
			u"window"_q;
	} else if (!handle) {
		result.refusal = u"hidden: the widget's own window carries no "
			u"QWindow handle - it was never shown"_q;
	} else if (top->isHidden()) {
		result.refusal = u"hidden: isHidden()"_q;
	} else if (!handle->isVisible()) {
		result.refusal = u"hidden: the QWindow is not visible, for example "
			u"Qt::WA_DontShowOnScreen"_q;
	}
	return result;
}

WindowExposure KeepWindowExposed(QWidget *widget) {
	auto result = ReadWindowExposure(widget);
	if (!result.refusal.isEmpty() || !kStacking || result.stayOnTop) {
		return result;
	}
	result.window->setFlag(Qt::WindowStaysOnTopHint, true);
	result.applied = StayOnTop(result.window.data());
	return result;
}

void RestoreWindowExposure(const WindowExposure &reading) {
	if (reading.applied && reading.window) {
		reading.window->setFlag(Qt::WindowStaysOnTopHint, false);
	}
}

QString WindowExposureText(const WindowExposure &reading) {
	const auto bit = [](bool value) {
		return value ? u"1"_q : u"0"_q;
	};
	const auto line = u"window exposure: target=%1 exposed=%2 active=%3 "
		u"stayOnTop=%4 applied=%5 stacking=%6 appState=%7 "
		u"focusWindow=%8"_q.arg(
			(reading.identity.isEmpty() ? u"none"_q : reading.identity),
			bit(reading.exposed),
			bit(reading.active),
			bit(reading.stayOnTop),
			bit(reading.applied),
			(kStacking ? u"macos"_q : u"none"_q),
			ApplicationStateName(reading.applicationState),
			reading.focusIdentity);
	return reading.refusal.isEmpty()
		? line
		: (line + u" - %1"_q.arg(reading.refusal));
}

namespace {

constexpr auto kWarmupBound = crl::time(3000);
constexpr auto kSettleBound = crl::time(2000);
constexpr auto kOcclusionBound = crl::time(3000);
constexpr auto kHeldWindow = crl::time(500);
constexpr auto kExposureBound = crl::time(3000);

const auto kNamePrefix = u"keep_exposed_"_q;

enum class LegKind {
	Window,
	Panel,
};

struct Leg {
	LegKind kind = LegKind::Window;
	QString name;
	base::unique_qptr<Ui::RpWidget> target;
	base::unique_qptr<Ui::RpWidget> cover;
	Qt::WindowFlags widgetFlags;
	WindowExposure baseline;
	WindowExposure control;
	WindowExposure reading;
	crl::time shownAt = 0;
	crl::time started = 0;
	int paints = 0;
	int paintMark = 0;
	bool built = false;
	bool exposedBeforeCover = false;
	bool occluded = false;
	bool held = false;
	bool exposedAfterHelper = false;
};

struct State {
	std::array<Leg, 2> legs;
};

[[nodiscard]] QString FlagsText(Qt::WindowFlags flags) {
	return u"0x"_q + QString::number(uint(flags), 16);
}

[[nodiscard]] QString StageName(const Leg &leg, const QString &what) {
	return u"keep-exposed self-test: %1: %2"_q.arg(leg.name, what);
}

[[nodiscard]] crl::time Elapsed(const Leg &leg) {
	return crl::now() - leg.started;
}

[[nodiscard]] QString LegText(const Leg &leg) {
	return u"%1 paints=%2 paintMark=%3 elapsed=%4"_q.arg(
		WindowExposureText(ReadWindowExposure(leg.target.get())),
		QString::number(leg.paints),
		QString::number(leg.paintMark),
		QString::number(Elapsed(leg)));
}

void CountPaints(not_null<Leg*> leg) {
	base::install_event_filter(leg->target.get(), [=](not_null<QEvent*> e) {
		if (e->type() == QEvent::Paint) {
			++leg->paints;
		}
		return base::EventFilterResult::Continue;
	});
}

[[nodiscard]] bool SameActivation(
		const WindowExposure &a,
		const WindowExposure &b) {
	return (a.active == b.active)
		&& (a.focusWindow.data() == b.focusWindow.data())
		&& (a.applicationState == b.applicationState);
}

[[nodiscard]] int HarnessWindowCount() {
	auto result = 0;
	for (const auto window : QGuiApplication::topLevelWindows()) {
		if (window->objectName().startsWith(kNamePrefix)) {
			++result;
		}
	}
	return result;
}

[[nodiscard]] base::unique_qptr<Ui::RpWidget> MakeOrdinaryWindow() {
	const auto screen = QGuiApplication::primaryScreen();
	if (!screen) {
		return nullptr;
	}
	auto result = base::make_unique_q<Ui::RpWidget>(nullptr);
	const auto raw = result.get();
	raw->setObjectName(kNamePrefix + u"target"_q);
	raw->setWindowTitle(u"Harness exposure window"_q);
	raw->setAttribute(Qt::WA_ShowWithoutActivating);
	raw->setAttribute(Qt::WA_QuitOnClose, false);
	raw->setAttribute(Qt::WA_OpaquePaintEvent);
	raw->paintOn([=](QPainter &p) {
		p.fillRect(raw->rect(), st::windowBgOver);
	});
	auto geometry = QRect(
		QPoint(),
		QSize(st::boxWidth, st::separatePanelTitleHeight * 3));
	geometry.moveCenter(screen->availableGeometry().center());
	raw->setGeometry(geometry);
	return result;
}

[[nodiscard]] base::unique_qptr<Ui::RpWidget> MakePanel() {
	auto result = base::make_unique_q<Ui::SeparatePanel>();
	const auto raw = result.get();
	raw->setWindowFlag(Qt::WindowStaysOnTopHint, false);
	raw->setObjectName(kNamePrefix + u"panel"_q);
	raw->setAttribute(Qt::WA_ShowWithoutActivating);
	raw->setAttribute(Qt::WA_QuitOnClose, false);
	raw->setTitle(rpl::single(u"Harness exposure panel"_q));
	raw->setInnerSize(QSize(
		st::separatePanelTitleHeight * 6,
		st::separatePanelTitleHeight * 4));
	return result;
}

void BuildTarget(not_null<Leg*> leg) {
	leg->target = (leg->kind == LegKind::Panel)
		? MakePanel()
		: MakeOrdinaryWindow();
	if (!leg->target) {
		return;
	}
	CountPaints(leg);
	leg->target->show();
	leg->widgetFlags = leg->target->windowFlags();
}

void BuildCover(not_null<Leg*> leg) {
	const auto handle = leg->target->windowHandle();
	auto cover = base::make_unique_q<Ui::RpWidget>(nullptr);
	const auto raw = cover.get();
	raw->setWindowFlags(Qt::WindowFlags(Qt::Window)
		| Qt::WindowDoesNotAcceptFocus);
	raw->setObjectName(kNamePrefix + u"cover"_q);
	raw->setWindowTitle(u"Harness exposure cover"_q);
	raw->setAttribute(Qt::WA_ShowWithoutActivating);
	raw->setAttribute(Qt::WA_QuitOnClose, false);
	raw->setAttribute(Qt::WA_OpaquePaintEvent);
	raw->paintOn([=](QPainter &p) {
		p.fillRect(raw->rect(), st::windowBg);
	});
	const auto margin = st::separatePanelTitleHeight;
	raw->setGeometry(handle->frameGeometry().marginsAdded(
		QMargins(margin, margin, margin, margin)));
	leg->cover = std::move(cover);
	raw->show();
}

void ReleaseLeg(not_null<Leg*> leg) {
	leg->cover = nullptr;
	leg->target = nullptr;
}

[[nodiscard]] QString FixtureSkip(const Leg &leg, bool needBuilt) {
	if (!kStacking) {
		return u"off macOS the helper is a documented no-op: Windows and "
			u"X11 never turn a covered window unexposed, and Wayland gives "
			u"clients no stacking control"_q;
	}
	const auto console = ReadConsoleLock();
	if (console.locked()) {
		return u"the console is locked, so occlusion and exposure cannot "
			u"be decided: "_q
			+ ConsoleLockText(console);
	} else if (needBuilt && !leg.built) {
		return u"the fixture gate failed"_q;
	}
	return QString();
}

[[nodiscard]] QString DecidingSkip(const Leg &leg) {
	const auto fixture = FixtureSkip(leg, true);
	if (!fixture.isEmpty()) {
		return fixture;
	} else if (!leg.occluded) {
		return u"no occlusion control: "_q + WindowExposureText(leg.control);
	}
	return QString();
}

[[nodiscard]] QString HelperSkip(const Leg &leg) {
	const auto deciding = DecidingSkip(leg);
	if (!deciding.isEmpty()) {
		return deciding;
	} else if (!leg.held) {
		return u"the premise did not hold"_q;
	}
	return QString();
}

[[nodiscard]] QString PaintSkip(const Leg &leg) {
	const auto helper = HelperSkip(leg);
	if (!helper.isEmpty()) {
		return helper;
	} else if (!leg.exposedAfterHelper) {
		return u"the helper did not expose the target"_q;
	}
	return QString();
}

[[nodiscard]] QString UndoSkip(const Leg &leg) {
	const auto deciding = DecidingSkip(leg);
	if (!deciding.isEmpty()) {
		return deciding;
	} else if (!leg.reading.applied) {
		return u"the helper applied nothing"_q;
	}
	return QString();
}

[[nodiscard]] QString TeardownSkip(const Leg &leg) {
	return (leg.target || leg.cover)
		? QString()
		: u"the leg built no window"_q;
}

void DecideFixture(not_null<Leg*> leg) {
	const auto target = leg->target.get();
	const auto handle = target ? target->windowHandle() : nullptr;
	leg->built = handle && handle->isVisible() && !StayOnTop(handle);
	leg->exposedBeforeCover = handle
		&& handle->isExposed()
		&& (leg->paints > 0);
	Check(
		leg->built,
		u"fixture gate: %1: the harness target is shown as a top-level "
		u"window at the normal level"_q.arg(leg->name),
		u"%1 widgetFlags=%2 primaryScreen=%3 exposedBeforeCover=%4"_q.arg(
			LegText(*leg),
			FlagsText(leg->widgetFlags),
			(QGuiApplication::primaryScreen() ? u"1"_q : u"0"_q),
			(leg->exposedBeforeCover ? u"1"_q : u"0"_q)));
}

void CoverSettledTarget(not_null<Leg*> leg) {
	leg->exposedBeforeCover = leg->exposedBeforeCover
		&& ReadWindowExposure(leg->target.get()).exposed;
	if (leg->built) {
		BuildCover(leg);
	}
}

void DecideControl(not_null<Leg*> leg) {
	leg->control = ReadWindowExposure(leg->target.get());
	const auto &control = leg->control;
	const auto cover = leg->cover ? leg->cover->windowHandle() : nullptr;
	const auto details = u"%1 cover=%2 elapsed=%3 bound=%4 "
		u"screenLocked=%5 exposedBeforeCover=%6 targetAge=%7"_q.arg(
			WindowExposureText(control),
			(cover ? RectText(cover->frameGeometry()) : u"none"_q),
			QString::number(Elapsed(*leg)),
			QString::number(kOcclusionBound),
			(ReadConsoleLock().locked() ? u"1"_q : u"0"_q),
			(leg->exposedBeforeCover ? u"1"_q : u"0"_q),
			QString::number(crl::now() - leg->shownAt));
	Check(
		(leg->baseline.focusWindow.data() == control.focusWindow.data())
			&& (leg->baseline.applicationState == control.applicationState)
			&& !control.active,
		u"%1: showing the harness target and its cover changed neither "
		u"the focus window nor the application state, and the target is "
		u"not active"_q.arg(leg->name),
		u"before the target: appState=%1 focusWindow=%2; under the cover: "
		u"%3"_q.arg(
			ApplicationStateName(leg->baseline.applicationState),
			leg->baseline.focusIdentity,
			WindowExposureText(control)));
	if (control.refusal.isEmpty()
		&& !control.exposed
		&& leg->exposedBeforeCover) {
		leg->occluded = true;
		Check(
			!control.exposed,
			u"%1: control: under the harness cover the target reads "
			u"isExposed() false within %2 ms, before the helper"_q.arg(
				leg->name,
				QString::number(kOcclusionBound)),
			details);
		leg->paintMark = leg->paints;
		return;
	}
	const auto why = !control.refusal.isEmpty()
		? u"the target was refused, so its occlusion cannot be read"_q
		: !leg->exposedBeforeCover
		? (u"the target was not exposed and painted right before the "
			u"cover, so an unexposed reading cannot be attributed to the "
			u"cover"_q)
		: (u"the target still read isExposed() true under the harness "
			u"cover after %1 ms - Qt received no occlusion change"_q.arg(
				kOcclusionBound));
	Skipped(
		StageName(*leg, u"occlusion control"_q),
		u"%1 - %2"_q.arg(why, details));
}

void DecidePremise(not_null<Leg*> leg) {
	const auto now = ReadWindowExposure(leg->target.get());
	leg->held = (leg->paints == leg->paintMark)
		&& now.refusal.isEmpty()
		&& !now.exposed;
	Check(
		leg->held,
		u"%1: premise: the covered target, which nothing asks to repaint, "
		u"stays unexposed and gets no paint for %2 ms - the symptom the "
		u"helper repairs"_q.arg(leg->name, QString::number(kHeldWindow)),
		LegText(*leg));
}

void DecideHelper(not_null<Leg*> leg) {
	const auto target = leg->target.get();
	const auto handle = target ? target->windowHandle() : nullptr;
	const auto settled = ReadWindowExposure(target);
	const auto &reading = leg->reading;
	const auto shown = target && !target->isHidden();
	const auto flags = target ? target->windowFlags() : Qt::WindowFlags();
	Check(
		reading.refusal.isEmpty()
			&& !reading.exposed
			&& !reading.stayOnTop
			&& reading.applied
			&& StayOnTop(handle)
			&& shown
			&& (flags == leg->widgetFlags),
		u"%1: the helper read the covered target unexposed, set "
		u"Qt::WindowStaysOnTopHint on its QWindow only, and left the "
		u"widget shown with its own flags unchanged"_q.arg(leg->name),
		u"%1 windowFlags=%2 widgetFlags=%3 widgetFlagsAtShow=%4 "
		u"hidden=%5"_q.arg(
			WindowExposureText(reading),
			(handle ? FlagsText(handle->flags()) : u"none"_q),
			FlagsText(flags),
			FlagsText(leg->widgetFlags),
			(shown ? u"0"_q : u"1"_q)));
	Check(
		settled.exposed,
		u"%1: within %2 ms of the helper the target reads isExposed() "
		u"true, with no repaint requested"_q.arg(
			leg->name,
			QString::number(kExposureBound)),
		u"paints=%1 paintMark=%2 elapsed=%3 bound=%4 %5"_q.arg(
			QString::number(leg->paints),
			QString::number(leg->paintMark),
			QString::number(Elapsed(*leg)),
			QString::number(kExposureBound),
			WindowExposureText(settled)));
	Check(
		SameActivation(reading, settled),
		u"%1: the target's isActive(), the focus window and the "
		u"application state read the same before the helper and once the "
		u"target is exposed"_q.arg(leg->name),
		u"before: %1; after: %2"_q.arg(
			WindowExposureText(reading),
			WindowExposureText(settled)));
	leg->exposedAfterHelper = target && settled.exposed;
	if (leg->exposedAfterHelper) {
		leg->paintMark = leg->paints;
		target->update();
	}
}

void DecidePaint(not_null<Leg*> leg) {
	Check(
		leg->paints > leg->paintMark,
		u"%1: once exposed, the target receives at least one paint within "
		u"%2 ms of its update()"_q.arg(
			leg->name,
			QString::number(kExposureBound)),
		u"%1 bound=%2"_q.arg(LegText(*leg), QString::number(kExposureBound)));
}

void DecideUndo(not_null<Leg*> leg) {
	const auto target = leg->target.get();
	const auto handle = target ? target->windowHandle() : nullptr;
	const auto second = KeepWindowExposed(target);
	RestoreWindowExposure(second);
	const auto keptAfterSecondUndo = StayOnTop(handle);
	RestoreWindowExposure(leg->reading);
	const auto after = ReadWindowExposure(target);
	const auto shown = target && !target->isHidden();
	const auto flags = target ? target->windowFlags() : Qt::WindowFlags();
	Check(
		second.stayOnTop && !second.applied && keptAfterSecondUndo,
		u"%1: a call on a window that already has the hint applies "
		u"nothing, and undoing that reading leaves the hint set"_q.arg(
			leg->name),
		u"second: %1; stayOnTopAfterItsUndo=%2"_q.arg(
			WindowExposureText(second),
			(keptAfterSecondUndo ? u"1"_q : u"0"_q)));
	Check(
		!after.stayOnTop && shown && (flags == leg->widgetFlags),
		u"%1: undoing the helper's reading clears the hint it set, with "
		u"the widget still shown and its own flags unchanged"_q.arg(
			leg->name),
		u"%1 windowFlags=%2 widgetFlags=%3 widgetFlagsAtShow=%4 "
		u"hidden=%5"_q.arg(
			WindowExposureText(after),
			(handle ? FlagsText(handle->flags()) : u"none"_q),
			FlagsText(flags),
			FlagsText(leg->widgetFlags),
			(shown ? u"0"_q : u"1"_q)));
	Check(
		SameActivation(leg->reading, after),
		u"%1: the undo activates nothing either"_q.arg(leg->name),
		u"before the helper: %1; after the undo: %2"_q.arg(
			WindowExposureText(leg->reading),
			WindowExposureText(after)));
}

void DecideTeardown(not_null<Leg*> leg) {
	const auto before = HarnessWindowCount();
	ReleaseLeg(leg);
	const auto after = HarnessWindowCount();
	Check(
		(after == 0) && (before > 0 || !leg->built),
		u"%1: the self-test destroyed the target and the cover it created, "
		u"so no harness window is left over the console"_q.arg(leg->name),
		u"before=%1 after=%2"_q.arg(before).arg(after));
}

void AppendRefusalStage(not_null<Runner*> runner) {
	runner->add({
		.name = u"keep-exposed self-test: refusals"_q,
		.then = [] {
			const auto failuresBefore = FailureCount();
			const auto none = KeepWindowExposed(nullptr);

			auto unshown = base::make_unique_q<Ui::RpWidget>(nullptr);
			unshown->setObjectName(kNamePrefix + u"unshown"_q);
			unshown->setAttribute(Qt::WA_QuitOnClose, false);
			const auto hidden = KeepWindowExposed(unshown.get());

			auto iconic = base::make_unique_q<Ui::RpWidget>(nullptr);
			iconic->setObjectName(kNamePrefix + u"minimized"_q);
			iconic->setAttribute(Qt::WA_ShowWithoutActivating);
			iconic->setAttribute(Qt::WA_QuitOnClose, false);
			iconic->setWindowState(Qt::WindowMinimized);
			const auto minimized = KeepWindowExposed(iconic.get());
			const auto minimizedHint = StayOnTop(iconic->windowHandle());

			const auto failuresAfter = FailureCount();
			unshown = nullptr;
			iconic = nullptr;

			Check(
				none.refusal.startsWith(u"null-widget:"_q) && !none.applied,
				u"refusals: a null widget is refused as null-widget, with "
				u"nothing applied"_q,
				WindowExposureText(none));
			Check(
				hidden.refusal.startsWith(u"hidden:"_q) && !hidden.applied,
				u"refusals: a top-level widget that was never shown is "
				u"refused as hidden, with nothing applied"_q,
				WindowExposureText(hidden));
			Check(
				minimized.refusal.startsWith(u"minimized:"_q)
					&& !minimized.applied
					&& !minimizedHint,
				u"refusals: a minimized top-level widget is refused as "
				u"minimized, with nothing applied and no hint on its "
				u"QWindow"_q,
				u"%1 stayOnTopAfter=%2"_q.arg(
					WindowExposureText(minimized),
					(minimizedHint ? u"1"_q : u"0"_q)));
			Check(
				failuresAfter == failuresBefore,
				u"refusals: a refusal is a returned value, not a logged "
				u"failure"_q,
				u"failuresBefore=%1 failuresAfter=%2"_q
					.arg(failuresBefore)
					.arg(failuresAfter));
		},
	});
}

void AppendLegStages(not_null<Runner*> runner, not_null<Leg*> leg) {
	runner->add({
		.name = StageName(*leg, u"fixture"_q),
		.skipReason = [=] { return FixtureSkip(*leg, false); },
		.run = [=] {
			leg->baseline = ReadWindowExposure(nullptr);
			BuildTarget(leg);
			leg->shownAt = crl::now();
			leg->started = crl::now();
		},
		.until = [=] {
			const auto target = leg->target.get();
			const auto handle = target ? target->windowHandle() : nullptr;
			return !target
				|| (Elapsed(*leg) >= kWarmupBound)
				|| (handle
					&& handle->isVisible()
					&& handle->isExposed()
					&& (leg->paints > 0));
		},
		.then = [=] { DecideFixture(leg); },
		.timeoutDetails = [=] { return LegText(*leg); },
	});

	runner->add({
		.name = StageName(*leg, u"settle before the cover"_q),
		.skipReason = [=] { return FixtureSkip(*leg, true); },
		.until = [=] {
			return (crl::now() - leg->shownAt) >= kSettleBound;
		},
		.then = [=] { CoverSettledTarget(leg); },
		.timeoutDetails = [=] { return LegText(*leg); },
	});

	runner->add({
		.name = StageName(*leg, u"occlusion control"_q),
		.skipReason = [=] { return FixtureSkip(*leg, true); },
		.run = [=] { leg->started = crl::now(); },
		.until = [=] {
			return !ReadWindowExposure(leg->target.get()).exposed
				|| (Elapsed(*leg) >= kOcclusionBound);
		},
		.then = [=] { DecideControl(leg); },
		.timeoutDetails = [=] { return LegText(*leg); },
	});

	runner->add({
		.name = StageName(
			*leg,
			u"premise: a covered target that nothing asks to repaint stays "
			u"unexposed and gets no paint"_q),
		.skipReason = [=] { return DecidingSkip(*leg); },
		.run = [=] { leg->started = crl::now(); },
		.until = [=] {
			return (leg->paints > leg->paintMark)
				|| ReadWindowExposure(leg->target.get()).exposed
				|| (Elapsed(*leg) >= kHeldWindow);
		},
		.then = [=] { DecidePremise(leg); },
		.timeoutDetails = [=] { return LegText(*leg); },
	});

	runner->add({
		.name = StageName(
			*leg,
			u"the helper exposes the covered target without activating "
			u"anything"_q),
		.skipReason = [=] { return HelperSkip(*leg); },
		.run = [=] {
			leg->reading = KeepWindowExposed(leg->target.get());
			leg->started = crl::now();
		},
		.until = [=] {
			return ReadWindowExposure(leg->target.get()).exposed
				|| (Elapsed(*leg) >= kExposureBound);
		},
		.then = [=] { DecideHelper(leg); },
		.timeoutDetails = [=] { return LegText(*leg); },
	});

	runner->add({
		.name = StageName(
			*leg,
			u"the exposed target paints a requested update"_q),
		.skipReason = [=] { return PaintSkip(*leg); },
		.run = [=] { leg->started = crl::now(); },
		.until = [=] {
			return (leg->paints > leg->paintMark)
				|| (Elapsed(*leg) >= kExposureBound);
		},
		.then = [=] { DecidePaint(leg); },
		.timeoutDetails = [=] { return LegText(*leg); },
	});

	runner->add({
		.name = StageName(*leg, u"undo restores the previous flag state"_q),
		.skipReason = [=] { return UndoSkip(*leg); },
		.then = [=] { DecideUndo(leg); },
	});

	runner->add({
		.name = StageName(*leg, u"teardown"_q),
		.skipReason = [=] { return TeardownSkip(*leg); },
		.then = [=] { DecideTeardown(leg); },
	});
}

}

void AppendKeepWindowExposedSelfTest(not_null<Runner*> runner) {
	const auto state = new State();
	state->legs[0].kind = LegKind::Window;
	state->legs[0].name = u"ordinary window"_q;
	state->legs[1].kind = LegKind::Panel;
	state->legs[1].name = u"separate panel"_q;

	runner->onFinish([=] {
		for (auto &leg : state->legs) {
			ReleaseLeg(&leg);
		}
	});

	AppendRefusalStage(runner);
	for (auto &leg : state->legs) {
		AppendLegStages(runner, &leg);
	}
}

}

#endif
