#pragma once

#include <QtWidgets/QWidget>

namespace Ui {
class InputField;
}

namespace Test {

template <typename T>
[[nodiscard]] std::vector<T*> FindAll(not_null<QWidget*> root) {
	auto result = std::vector<T*>();
	for (const auto widget : root->findChildren<QWidget*>()) {
		if (const auto typed = dynamic_cast<T*>(widget)) {
			result.push_back(typed);
		}
	}
	return result;
}

template <typename T>
[[nodiscard]] T *FindFirst(not_null<QWidget*> root) {
	const auto all = FindAll<T>(root);
	return all.empty() ? nullptr : all.front();
}

template <typename T>
[[nodiscard]] std::vector<T*> FindVisible(not_null<QWidget*> root) {
	auto result = FindAll<T>(root);
	result.erase(
		ranges::remove_if(result, [](T *widget) {
			return !static_cast<QWidget*>(widget)->isVisible();
		}),
		end(result));
	return result;
}

[[nodiscard]] QWidget *FindByObjectName(
	not_null<QWidget*> root,
	const QString &name);

struct LiveWidgetSnapshot {
	QWidget *widget = nullptr;
	int generation = 0;
};

struct LiveActionSnapshot {
	bool available = false;
	int generation = 0;
	int invocationCount = 0;
	bool repeatable = false;
};

void PublishLiveWidget(
	const QString &key,
	not_null<QWidget*> widget);
[[nodiscard]] LiveWidgetSnapshot ReadLiveWidget(const QString &key);

void PublishLiveAction(
	const QString &key,
	not_null<QObject*> context,
	Fn<void()> action,
	bool repeatable = false);
[[nodiscard]] LiveActionSnapshot ReadLiveAction(const QString &key);
[[nodiscard]] bool InvokeLiveAction(const QString &key);

struct ButtonStateReading {
	bool disabled = false;
	bool enabled = false;
	bool visible = false;
	QString identity;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty();
	}
	[[nodiscard]] bool usable() const {
		return read() && visible && enabled && !disabled;
	}
};

[[nodiscard]] ButtonStateReading ReadButtonState(QWidget *widget);

[[nodiscard]] QString ButtonStateDetails(const ButtonStateReading &reading);


void Click(not_null<QWidget*> widget, std::optional<QPoint> point = {});

enum class PressOriginRefusal {
	None,
	TopLevelTarget,
	NativeTarget,
	DisabledTarget,
	PointOutside,
	OriginUnreachable,
};

struct PressOrigin {
	bool pressSent = false;
	bool delivered = false;
	bool displaced = false;
	bool restored = false;
	bool pressAccepted = false;
	bool targetAlive = false;
	bool cursorStable = false;
	bool geometryChangedByPress = false;
	int moveEventsWithheld = 0;
	int paintsWhileDisplaced = 0;
	QPoint point;
	QPoint cursorBefore;
	QPoint cursorAfter;
	QPoint displacement;
	QPoint originSeen;
	QPoint pressGlobal;
	QString target;
	PressOriginRefusal refusal = PressOriginRefusal::None;
	QString reason;
};

PressOrigin ClickWithPressOrigin(
	not_null<QWidget*> widget,
	std::optional<QPoint> point = {});
[[nodiscard]] QString PressOriginRefusalName(PressOriginRefusal refusal);
[[nodiscard]] QString PressOriginDetails(const PressOrigin &reading);

void TypeText(not_null<QWidget*> widget, const QString &text);

void CommitText(not_null<QWidget*> widget, const QString &text);

void Drag(
	not_null<QWidget*> widget,
	QPoint from,
	QPoint to,
	int steps = 8,
	Qt::KeyboardModifiers modifiers = Qt::NoModifier);

[[nodiscard]] bool DragPressAndMoves(
	not_null<QWidget*> widget,
	QPoint from,
	QPoint to,
	int steps = 8,
	Qt::KeyboardModifiers modifiers = Qt::NoModifier);

void DragRelease(
	not_null<QWidget*> widget,
	QPoint to,
	Qt::KeyboardModifiers modifiers = Qt::NoModifier);

struct WheelDelivery {
	bool delivered = false;
	QString receiver;
	QString inert;
	QString refusal;
};

WheelDelivery Wheel(
	not_null<QWidget*> widget,
	QPoint angleDelta,
	std::optional<QPoint> point = {});
[[nodiscard]] QString WheelDeliveryDetails(const WheelDelivery &reading);

enum class TextDropRefusal {
	None,
	ViewportRefusesDrops,
	EnterNotAccepted,
	DropNotAccepted,
	Unsupported,
};

struct TextDrop {
	bool delivered = false;
	bool enterAccepted = false;
	bool dropSent = false;
	bool dropAccepted = false;
	bool fieldAlive = false;
	int textLength = 0;
	int fieldLengthBefore = 0;
	int fieldLengthAfter = 0;
	QString target;
	QStringList shielded;
	TextDropRefusal refusal = TextDropRefusal::None;
	QString reason;
};

[[nodiscard]] QString TextDropRefusalName(TextDropRefusal refusal);
TextDrop DropText(not_null<Ui::InputField*> field, const QString &text);
[[nodiscard]] QString TextDropDetails(const TextDrop &reading);

void PressKey(
	not_null<QWidget*> widget,
	int key,
	Qt::KeyboardModifiers modifiers = Qt::NoModifier);

void Settle(Fn<void()> action);

void SettlePostponedCalls();

inline constexpr auto kActivationNoteEvery = 10;

struct WindowActivation {
	bool injected = false;
	bool focusWindowSet = false;
	bool activeWindow = false;
	int attempts = 0;
	int notes = 0;
	QString identity;
	QString refusal;
};

[[nodiscard]] WindowActivation ReadWindowActivation(
	QWidget *widget = nullptr);
WindowActivation ForceWindowActive(QWidget *widget = nullptr);

WindowActivation ClearWindowActive();

[[nodiscard]] QString WindowActivationDetails(
	const WindowActivation &reading);

}
