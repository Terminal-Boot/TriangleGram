#pragma once

#include "window/themes/window_theme_preview.h"
#include "base/platform/base_platform_info.h"

namespace Platform {

inline bool NativeTitleRequiresShadow() {
	return Platform::IsWindows();
}

inline bool WindowTitleAlignsLeft() {
	return IsMac26_0OrGreater();
}

int PreviewTitleHeight();
void PreviewWindowFramePaint(QImage &preview, const style::palette &palette, QColor bg, QRect body, int outerWidth);

}


#ifndef Q_OS_MAC

namespace Platform {

inline int PreviewTitleHeight() {
	return Window::Theme::DefaultPreviewTitleHeight();
}

inline void PreviewWindowFramePaint(QImage &preview, const style::palette &palette, QColor bg, QRect body, int outerWidth) {
	return Window::Theme::DefaultPreviewWindowFramePaint(preview, palette, body, outerWidth);
}

}

#endif
