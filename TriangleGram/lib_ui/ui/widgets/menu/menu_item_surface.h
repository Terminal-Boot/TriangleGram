#pragma once

#include "trianglegram/trianglegram_ui_settings.h"
#include "ui/effects/ripple_animation.h"
#include "ui/painter.h"
#include "styles/style_widgets.h"

namespace Ui::Menu {

[[nodiscard]] inline QRectF ItemSurfaceRect(QRect rect) {
	if (!TriangleGramUiSettings::isModernUi()
		|| rect.width() <= style::ConvertScale(24)
		|| rect.height() <= style::ConvertScale(8)) {
		return {};
	}
	const auto dx = style::ConvertScale(6);
	const auto dy = style::ConvertScale(1);
	return QRectF(rect.adjusted(dx, dy, -dx, -dy));
}

inline QImage ItemRippleMask(QSize size) {
	const auto pill = ItemSurfaceRect(QRect(QPoint(), size));
	if (pill.isEmpty()) {
		return Ui::RippleAnimation::RectMask(size);
	}
	return Ui::RippleAnimation::MaskByDrawer(size, false, [=](QPainter &p) {
		const auto radius = style::ConvertScale(8);
		p.drawRoundedRect(pill, radius, radius);
	});
}

inline void PaintItemSurface(
		QPainter &p,
		const style::Menu &st,
		QRect rect,
		bool selected) {
	const auto pill = ItemSurfaceRect(rect);
	if (pill.isEmpty()) {
		if (selected && st.itemBgOver->c.alpha() < 255) {
			p.fillRect(rect, st.itemBg);
		}
		p.fillRect(rect, selected ? st.itemBgOver : st.itemBg);
		return;
	}
	p.fillRect(rect, st.itemBg);
	if (selected) {
		const auto radius = style::ConvertScale(8);
		const auto dark = (st.itemBg->c.lightness() < 128);
		p.save();
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(QPen(dark ? QColor(255, 255, 255, 32) : QColor(15, 23, 42, 16), 1.));
		p.setBrush(st.itemBgOver);
		p.drawRoundedRect(pill.adjusted(.5, .5, -.5, -.5), radius - .5, radius - .5);
		p.restore();
	}
}

inline void PaintItemSurface(
		QPainter &p,
		const style::Menu &st,
		QSize size,
		bool selected) {
	PaintItemSurface(p, st, QRect(QPoint(), size), selected);
}

}
