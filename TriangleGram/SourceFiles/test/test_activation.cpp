#if defined _DEBUG || defined TDESKTOP_RELEASE_TEST_HARNESS

#include "test/test_activation.h"

#include "base/unique_qptr.h"
#include "core/application.h"
#include "test/test_log.h"
#include "test/test_runner.h"
#include "test/test_widgets.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "window/window_controller.h"

#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QTextEdit>

#include "styles/palette.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

namespace Test {
namespace {

constexpr auto kSelfTestPolls = 12;

const auto kTyped = u"harness"_q;

struct Fixture {
	base::unique_qptr<Ui::RpWidget> container;
	base::unique_qptr<Ui::RpWidget> stray;
	Ui::InputField *field = nullptr;
	int changes = 0;
	rpl::lifetime lifetime;
};

struct FocusReading {
	bool focusWindowSet = false;
	bool activeWindow = false;
	bool baseHasFocus = false;
	bool derivedHasFocus = false;
	bool focusInsideField = false;
	QString focusWidgetClass;
	QString text;
};

[[nodiscard]] FocusReading ReadFocus(Ui::InputField *field) {
	const auto activation = ReadWindowActivation(field);
	auto result = FocusReading();
	result.focusWindowSet = activation.focusWindowSet;
	result.activeWindow = activation.activeWindow;
	const auto focused = QApplication::focusWidget();
	result.focusWidgetClass = focused
		? QString::fromLatin1(focused->metaObject()->className())
		: u"none"_q;
	if (!field) {
		return result;
	}
	result.baseHasFocus = static_cast<QWidget*>(field)->hasFocus();
	result.derivedHasFocus = field->hasFocus();
	result.focusInsideField = focused && field->isAncestorOf(focused);
	result.text = field->getLastText();
	return result;
}

[[nodiscard]] QString Describe(
		const QString &label,
		const FocusReading &reading) {
	return u"%1: focusWindowSet=%2 activeWindow=%3 baseHasFocus=%4 "
		"derivedHasFocus=%5 focusInsideField=%6 focusWidget=%7 "
		"text=\"%8\""_q
		.arg(label)
		.arg(reading.focusWindowSet ? 1 : 0)
		.arg(reading.activeWindow ? 1 : 0)
		.arg(reading.baseHasFocus ? 1 : 0)
		.arg(reading.derivedHasFocus ? 1 : 0)
		.arg(reading.focusInsideField ? 1 : 0)
		.arg(reading.focusWidgetClass, reading.text);
}

[[nodiscard]] bool BuildFixture(Fixture &fixture) {
	const auto window = Core::App().activePrimaryWindow();
	if (!window) {
		return false;
	}
	const auto skip = st::defaultActiveButton.height / 2;
	const auto width = st::boxWidth;
	fixture.container = base::make_unique_q<Ui::RpWidget>(
		window->widget().get());
	const auto container = fixture.container.get();
	container->paintOn([=](QPainter &p) {
		p.fillRect(container->rect(), st::windowBgOver);
	});
	const auto field = Ui::CreateChild<Ui::InputField>(
		container,
		st::defaultInputField,
		rpl::single(u"Harness"_q));
	field->resize(width, field->height());
	field->move(skip, skip);
	container->setGeometry(
		0,
		0,
		width + skip * 2,
		field->height() + skip * 2);
	field->show();
	container->show();
	fixture.field = field;
	const auto counter = &fixture.changes;
	field->changes() | rpl::on_next([=] {
		++*counter;
	}, fixture.lifetime);
	fixture.stray = base::make_unique_q<Ui::RpWidget>(nullptr);
	return true;
}

}

void AppendWindowActivationSelfTest(not_null<Runner*> runner) {
	struct State {
		Fixture fixture;
		WindowActivation cleared;
		WindowActivation activation;
		WindowActivation polled;
		WindowActivation strayRead;
		WindowActivation strayForced;
		FocusReading inactive;
		FocusReading active;
		QString wrapperText;
		QString editorText;
		QString typedVia;
		int wrapperChanges = 0;
		int editorChanges = 0;
		int attemptsBefore = 0;
		int notesBefore = 0;
		int failuresBefore = 0;
		bool built = false;
	};
	const auto state = new State();

	runner->add({
		.name = u"window activation self-test: an inactive window silences "
			"focus, and activation restores it"_q,
		.run = [=] {
			state->built = BuildFixture(state->fixture);
			Check(
				state->built,
				u"fixture gate: the self-test fixture was built"_q,
				state->built
					? QString()
					: u"Core::App().activePrimaryWindow() is null"_q);
			if (!state->built) {
				return;
			}
			const auto field = state->fixture.field;
			state->cleared = ClearWindowActive();
			field->setFocusFast();
			state->inactive = ReadFocus(field);
			state->activation = ForceWindowActive(field);
			field->setFocusFast();
			state->active = ReadFocus(field);
		},
		.then = [=] {
			if (!state->built) {
				return;
			}
			const auto inactive = Describe(u"inactive"_q, state->inactive);
			const auto active = Describe(u"active"_q, state->active);
			Check(
				!state->inactive.focusWindowSet,
				u"clearing the focus window through the QPA seam really "
				"removes it, so the failing shape is reached and not "
				"merely described"_q,
				u"%1 - %2"_q.arg(
					WindowActivationDetails(state->cleared),
					inactive));
			Check(
				!state->inactive.focusWindowSet
					&& !state->inactive.activeWindow,
				u"the Qt-level activation this helper owns is gone, so "
				"every isActiveWindow()-routed and focusWindow()-routed "
				"branch now reads false"_q,
				inactive);
			Note(u"window activation self-test: the cleared half still "
				"reads derivedHasFocus=%1 focusInsideField=%2 "
				"focusWidget=%3 - QWidget::isActiveWindow() ends in a "
				"fallback to QPlatformWindow::isActive() "
				"(qwidget.cpp), so on a host whose OS window is "
				"genuinely active it answers true all the same and "
				"setFocus() (qwidget.cpp) promotes the inner editor as "
				"usual. The full silence of this signature needs a "
				"genuinely inactive platform window - a locked or "
				"unattended console."_q
				.arg(state->inactive.derivedHasFocus ? 1 : 0)
				.arg(state->inactive.focusInsideField ? 1 : 0)
				.arg(state->inactive.focusWidgetClass));
			Check(
				state->activation.injected
					&& state->activation.focusWindowSet,
				u"Test::ForceWindowActive puts the application's focus "
				"window back in the same turn it was asked in"_q,
				WindowActivationDetails(state->activation));
			Check(
				state->active.derivedHasFocus
					&& !state->active.baseHasFocus,
				u"Ui::InputField::hasFocus() answers true for the very "
				"wrapper whose QWidget::hasFocus() answers false, which is "
				"the reading a generic finder's QWidget* would have given"_q,
				active);
			Check(
				state->active.focusInsideField
					&& (state->active.focusWidgetClass == u"QTextEdit"_q),
				u"the focus is inside the field, on the inner editor whose "
				"nearest Q_OBJECT ancestor is what a log prints as "
				"focusWidget=QTextEdit"_q,
				active);
		},
	});

	runner->add({
		.name = u"window activation self-test: typing lands only in the raw "
			"editor"_q,
		.run = [=] {
			if (!state->built) {
				return;
			}
			const auto field = state->fixture.field;
			ForceWindowActive(field);
			state->fixture.changes = 0;
			TypeText(field, kTyped);
			state->wrapperText = field->getLastText();
			state->wrapperChanges = state->fixture.changes;
			state->fixture.changes = 0;
			TypeText(field->rawTextEdit(), kTyped);
			state->editorText = field->getLastText();
			state->editorChanges = state->fixture.changes;
			state->typedVia = u"keys"_q;
			if (state->editorText.isEmpty()) {
				CommitText(field->rawTextEdit(), kTyped);
				state->editorText = field->getLastText();
				state->editorChanges = state->fixture.changes;
				state->typedVia = u"commit"_q;
			}
		},
		.then = [=] {
			if (!state->built) {
				return;
			}
			const auto details = u"wrapperText=\"%1\" wrapperChanges=%2 "
				"editorText=\"%3\" editorChanges=%4 typedVia=%5 - %6"_q
				.arg(state->wrapperText)
				.arg(state->wrapperChanges)
				.arg(state->editorText)
				.arg(state->editorChanges)
				.arg(
					state->typedVia,
					Describe(u"typed"_q, ReadFocus(state->fixture.field)));
			Check(
				state->wrapperText.isEmpty()
					&& (state->wrapperChanges == 0),
				u"Test::TypeText aimed at the Ui::InputField wrapper "
				"inserts nothing and fires no changes(), because the "
				"wrapper does not own the key route"_q,
				details);
			Check(
				(state->editorText == kTyped)
					&& (state->editorChanges > 0),
				u"the same helper aimed at rawTextEdit() inserts the text, "
				"proven by the field's own getLastText()"_q,
				details);
		},
	});

	runner->add({
		.name = u"window activation self-test: re-assertion inside a "
			"bounded wait"_q,
		.run = [=] {
			if (!state->built) {
				return;
			}
			state->polled = ReadWindowActivation(state->fixture.field);
			state->attemptsBefore = state->polled.attempts;
			state->notesBefore = state->polled.notes;
		},
		.until = [=] {
			if (!state->built) {
				return true;
			}
			state->polled = ForceWindowActive(state->fixture.field);
			return (state->polled.attempts - state->attemptsBefore)
				>= kSelfTestPolls;
		},
		.then = [=] {
			if (!state->built) {
				return;
			}
			const auto polls = state->polled.attempts
				- state->attemptsBefore;
			const auto notes = state->polled.notes - state->notesBefore;
			const auto details = u"%1 polls=%2 notes=%3 attemptsBefore=%4 "
				"notesBefore=%5 kActivationNoteEvery=%6"_q
				.arg(WindowActivationDetails(state->polled))
				.arg(polls)
				.arg(notes)
				.arg(state->attemptsBefore)
				.arg(state->notesBefore)
				.arg(kActivationNoteEvery);
			Check(
				polls >= kSelfTestPolls,
				u"activation was re-asserted on every poll of a bounded "
				"wait, and the attempt count is reported at pass time"_q,
				details);
			Check(
				state->polled.focusWindowSet,
				u"the application still has a focus window at the end of "
				"the wait, which a one-shot activation could not promise"_q,
				details);
			Check(
				notes <= (kSelfTestPolls / kActivationNoteEvery) + 1,
				u"the re-assertion note stayed capped, so a 50ms-tick wait "
				"cannot flood the log"_q,
				details);
		},
		.timeoutDetails = [=] {
			return WindowActivationDetails(state->polled);
		},
	});

	runner->add({
		.name = u"window activation self-test: refusal"_q,
		.run = [=] {
			if (!state->built) {
				return;
			}
			state->failuresBefore = FailureCount();
			const auto stray = state->fixture.stray.get();
			state->strayRead = ReadWindowActivation(stray);
			state->strayForced = ForceWindowActive(stray);
		},
		.then = [=] {
			if (!state->built) {
				return;
			}
			Check(
				!state->strayRead.injected
					&& state->strayRead.refusal.contains(
						u"no QWindow handle"_q),
				u"a widget whose own window carries no QWindow handle is "
				"refused by name, never silently retargeted at another "
				"top-level the caller did not ask for"_q,
				WindowActivationDetails(state->strayRead));
			Check(
				!state->strayForced.injected
					&& (state->strayForced.refusal
						== state->strayRead.refusal),
				u"the imperative helper refuses that widget with exactly "
				"the text the pure reading gave, so a poll and a verdict "
				"quote the same refusal"_q,
				WindowActivationDetails(state->strayForced));
			Check(
				state->strayForced.focusWindowSet,
				u"a refused activation leaves the application's focus "
				"window exactly as it was"_q,
				WindowActivationDetails(state->strayForced));
			Check(
				FailureCount() == state->failuresBefore,
				u"the refusal is a returned value and not a logged "
				"failure: only the caller knows whether it is one"_q,
				u"failuresBefore=%1 failuresAfter=%2"_q
					.arg(state->failuresBefore)
					.arg(FailureCount()));
		},
	});

	runner->add({
		.name = u"window activation self-test: teardown"_q,
		.run = [=] {
			const auto restored = ForceWindowActive();
			state->fixture.lifetime.destroy();
			state->fixture.field = nullptr;
			state->fixture.container = nullptr;
			state->fixture.stray = nullptr;
			Note(u"window activation self-test: fixture released, "
				"container=%1 stray=%2 field=%3 - %4"_q
				.arg(state->fixture.container ? 1 : 0)
				.arg(state->fixture.stray ? 1 : 0)
				.arg(state->fixture.field ? 1 : 0)
				.arg(WindowActivationDetails(restored)));
		},
	});
}

}

#endif
