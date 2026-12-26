#pragma once

#include <QtGui/QGuiApplication>

namespace base {

[[nodiscard]] inline bool IsCtrlPressed() {
	return (QGuiApplication::keyboardModifiers() == Qt::ControlModifier);
}

[[nodiscard]] inline bool IsAltPressed() {
	return (QGuiApplication::keyboardModifiers() == Qt::AltModifier);
}

[[nodiscard]] inline bool IsShiftPressed() {
	return (QGuiApplication::keyboardModifiers() == Qt::ShiftModifier);
}

}
