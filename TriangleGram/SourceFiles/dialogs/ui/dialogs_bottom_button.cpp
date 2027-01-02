#include "dialogs/ui/dialogs_bottom_button.h"

#include "ui/effects/radial_animation.h"
#include "ui/painter.h"
#include "styles/style_dialogs.h"
#include "styles/style_dialogs_widget.h"
#include "styles/style_widgets.h"
#include "styles/style_window.h"

namespace Dialogs {

namespace {

void PaintUpdateIcon(QPainter &p, QRect box) {
	p.translate(box.topLeft());
	p.scale(box.width() / 24., box.width() / 24.);
	auto pen = p.pen();
	pen.setWidthF(1.9);
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	p.setPen(pen);
	auto arrow = QPainterPath();
	arrow.moveTo(12, 17);
	arrow.lineTo(12, 5);
	arrow.moveTo(6, 11);
	arrow.lineTo(12, 5);
	arrow.lineTo(18, 11);
	arrow.moveTo(5, 20);
	arrow.lineTo(19, 20);
	p.drawPath(arrow);
}

}

BottomButton::BottomButton(
	QWidget *parent,
	const QString &text,
	const style::FlatButton &st,
	const style::icon &icon,
	const style::icon &iconOver,
	bool isUpdateButton)
: RippleButton(parent, st.ripple)
, _text(text)
, _st(st)
, _icon(icon)
, _iconOver(iconOver)
, _isUpdateButton(isUpdateButton) {
	resize(st::columnMinimalWidthLeft, _st.height);

	if (_isUpdateButton) {
		setToolTip(text);
	}
}

void BottomButton::setText(const QString &text) {
	_text = text;
	update();
}

void BottomButton::radialAnimationCallback() {
	if (!anim::Disabled() && width() < st::columnMinimalWidthLeft) {
		update();
	}
}

void BottomButton::onStateChanged(
		State was,
		StateChangeSource source) {
	RippleButton::onStateChanged(was, source);
	if ((was & StateFlag::Disabled) != (state() & StateFlag::Disabled)) {
		_loading = isDisabled()
			? std::make_unique<Ui::InfiniteRadialAnimation>(
				[=] { radialAnimationCallback(); },
				st::dialogsLoadMoreLoading)
			: nullptr;
		if (_loading) {
			_loading->start();
		}
	}
	update();
}

void BottomButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto over = isOver() && !isDisabled();
	const auto &font = over ? _st.overFont : _st.font;
	const auto &icon = over ? _iconOver : _icon;
	const auto wide = width() >= st::columnMinimalWidthLeft;
	auto r = QRect(0, height() - _st.height, width(), _st.height);

	if (_isUpdateButton) {
		p.fillRect(r, st::dialogsBg);
		r = r.marginsRemoved(st::dialogsInstallUpdatePadding);
		const auto radius = r.height() / 2.;
		auto path = QPainterPath();
		path.addRoundedRect(r, radius, radius);
		p.setRenderHint(QPainter::Antialiasing);
		p.setClipPath(path);
	}
	p.fillRect(r, over ? _st.overBgColor : _st.bgColor);
	if (!isDisabled()) {
		paintRipple(p, 0, 0);
	}

	p.setFont(font);
	p.setRenderHint(QPainter::TextAntialiasing);
	p.setPen(over ? _st.overColor : _st.color);
	if (_isUpdateButton) {
		const auto size = style::ConvertScale(20);
		const auto skip = wide ? st::dialogsInstallUpdateIconSkip : 0;
		const auto text = wide
			? font->elided(_text, r.width() - size - 3 * skip)
			: QString();
		const auto textWidth = font->width(text);
		const auto left = (width() - size - skip - textWidth) / 2;
		if (wide) {
			p.drawText(
				style::rtlrect(left + size + skip, r.y(), textWidth, r.height(), width()),
				Qt::AlignCenter,
				text);
		}
		const auto box = style::rtlrect(left, (height() - size) / 2, size, size, width());
		PaintUpdateIcon(p, box);
	} else if (wide) {
		r.setTop(_st.textTop);
		p.drawText(r, _text, style::al_top);
	} else if (isDisabled() && _loading) {
		_loading->draw(
			p,
			QPoint(
				(width() - st::dialogsLoadMoreLoading.size.width()) / 2,
				(height() - st::dialogsLoadMoreLoading.size.height()) / 2),
			width());
	} else {
		icon.paintInCenter(p, r);
	}
}

}
