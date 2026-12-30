#pragma once

#include "trianglegram/trianglegram_ui_settings.h"
#include "trianglegram/ui/modern_ui.h"
#include "ui/effects/ripple_animation.h"
#include "ui/painter.h"
#include "ui/style/style_core_scale.h"

namespace Settings::RowSurface {

[[nodiscard]] inline QRect Bounds(QSize size) {
	if (!TriangleGramUiSettings::isModernUi()
		|| size.width() <= style::ConvertScale(64)
		|| size.height() < style::ConvertScale(28)) {
		return {};
	}
	const auto dx = style::ConvertScale(10);
	const auto dy = style::ConvertScale(2);
	return QRect(QPoint(), size).adjusted(dx, dy, -dx, -dy);
}

inline void Paint(QPainter &p, QSize size, QColor color) {
	const auto bounds = Bounds(size);
	if (bounds.isEmpty()) {
		p.fillRect(QRect(QPoint(), size), color);
	} else {
		TriangleGram::ModernUi::PaintGlassDialogRow(
			p, bounds, style::ConvertScale(10), color, false, true);
	}
}

[[nodiscard]] inline QImage RippleMask(QSize size) {
	const auto bounds = Bounds(size);
	if (bounds.isEmpty()) {
		return Ui::RippleAnimation::RectMask(size);
	}
	return Ui::RippleAnimation::MaskByDrawer(size, false, [=](QPainter &p) {
		const auto radius = style::ConvertScale(10);
		p.drawRoundedRect(QRectF(bounds), radius, radius);
	});
}

}
