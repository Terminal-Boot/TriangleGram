#pragma once

#include "ui/platform/ui_platform_utility.h"

#include <QtCore/QPoint>

class QPainter;
class QPaintEvent;

namespace Ui {
namespace Platform {

inline bool TranslucentWindowsSupported() {
	return true;
}

inline void InitOnTopPanel(not_null<QWidget*> panel) {
}

inline void DeInitOnTopPanel(not_null<QWidget*> panel) {
}

inline void ReInitOnTopPanel(not_null<QWidget*> panel) {
}

inline void ShowOverAll(not_null<QWidget*> widget, bool canFocus) {
}

inline void AcceptAllMouseInput(not_null<QWidget*> widget) {
}

inline void KeepOnCurrentSpace(not_null<QWidget*> widget) {
}

inline void ClearTransientParent(not_null<QWidget*> widget) {
}

inline void SetForeignTransientParent(
		not_null<QWidget*> widget,
		const ForeignParent &parent) {
}

inline void DisableSystemWindowResize(not_null<QWidget*> widget, QSize ratio) {
}

inline constexpr bool UseMainQueueGeneric() {
	return true;
}

inline bool WindowMarginsSupported() {
	return false;
}

inline void SetWindowMargins(not_null<QWidget*> widget, const QMargins &margins) {
}

inline SystemTextReplaceResult FindSystemTextReplace(const QString &) {
	return {};
}

}
}
