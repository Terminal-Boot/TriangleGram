#include "ui/widgets/box_content_divider.h"

#include "trianglegram/trianglegram_ui_settings.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"
#include "styles/palette.h"

#include <QtGui/QPainter>
#include <QtGui/QtEvents>

namespace Ui {

BoxContentDivider::BoxContentDivider(
	QWidget *parent,
	int height,
	const style::DividerBar &st,
	RectParts parts)
: RpWidget(parent)
, _st(st)
, _parts(parts) {
	resize(width(), height);
}

void BoxContentDivider::paintEvent(QPaintEvent *e) {
	QPainter p(this);

	p.fillRect(e->rect(), _st.bg);
	if (TriangleGramUiSettings::isModernUi()) {
		const auto isDark = (_st.bg->c.lightness() < 128);
		const auto lineColor = isDark
			? QColor(255, 255, 255, 14)
			: QColor(15, 23, 42, 12);
		if (_parts & RectPart::Top) {
			p.fillRect(0, 0, width(), 1, lineColor);
		}
		if (_parts & RectPart::Bottom) {
			p.fillRect(0, height() - 1, width(), 1, lineColor);
		}
		return;
	}
	if (_parts & RectPart::Top) {
		paintTop(p);
	}
	if (_parts & RectPart::Bottom) {
		paintBottom(p);
	}
}

void BoxContentDivider::paintTop(QPainter &p, int skip) {
	const auto dividerFillTop = QRect(
		0,
		skip,
		width(),
		_st.top.height());
	_st.top.fill(p, dividerFillTop);
}

void BoxContentDivider::paintBottom(QPainter &p, int skip) {
	const auto dividerFillBottom = myrtlrect(
		0,
		height() - skip - _st.bottom.height(),
		width(),
		_st.bottom.height());
	_st.bottom.fill(p, dividerFillBottom);
}

const style::color &BoxContentDivider::color() const {
	return _st.bg;
}

}
