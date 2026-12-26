#pragma once

#include "ui/platform/ui_platform_utility.h"

class QPainter;
class QPaintEvent;

namespace Ui {
namespace Platform {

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

inline void DisableSystemWindowResize(not_null<QWidget*> widget, QSize ratio) {
}

inline constexpr bool UseMainQueueGeneric() {
	return true;
}

inline void FixPopupMenuNativeEmojiPopup(not_null<PopupMenu*> menu) {
}

inline SystemTextReplaceResult FindSystemTextReplace(const QString &) {
	return {};
}

}
}
