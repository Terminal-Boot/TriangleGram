#include "ui/widgets/side_bar_button.h"

#include "trianglegram/trianglegram_ui_settings.h"
#include "ui/effects/ripple_animation.h"
#include "ui/painter.h"
#include "styles/style_widgets.h"

#include <QtGui/QLinearGradient>
#include <QtGui/QPainterPath>
#include <QtGui/QtEvents>
#include <QAccessible>
#include <algorithm>

namespace Ui {
namespace {

constexpr auto kMaxLabelLines = 3;
constexpr auto kPremiumLockedOpacity = 0.6;

}

SideBarButton::SideBarButton(
	not_null<QWidget*> parent,
	const TextWithEntities &title,
	const style::SideBarButton &st,
	Text::MarkedContext context,
	Fn<bool()> paused)
: RippleButton(parent, st.ripple)
, _st(st)
, _text(_st.minTextWidth)
, _paused(paused)
, _context(std::move(context)) {
	_context.repaint = [this] { update(); };
	_text.setMarkedText(
		_st.style,
		title,
		kMarkupTextOptions,
		_context);
	setAttribute(Qt::WA_OpaquePaintEvent);

	style::PaletteChanged(
	) | rpl::on_next([this] {
		_iconCache = _iconCacheActive = QImage();
		_lock.iconCache = _lock.iconCacheActive = QImage();
		update();
	}, lifetime());
}

void SideBarButton::setActive(bool active) {
	if (_active == active) {
		return;
	}
	_active = active;
	if (isPageTab()) {
		auto event = QAccessibleEvent(
			this,
			active ? QAccessible::SelectionAdd : QAccessible::SelectionRemove);
		QAccessible::updateAccessibility(&event);
	}
	update();
}

AccessibilityState SideBarButton::accessibilityState() const {
	auto state = RippleButton::accessibilityState();
	if (isPageTab()) {
		state.selectable = !_lock.locked;
		state.selected = _active;
	}
	return state;
}

void SideBarButton::setBadge(const QString &badge, bool muted) {
	if (_badge.toString() == badge && _badgeMuted == muted) {
		return;
	}
	_badge.setText(_st.badgeStyle, badge);
	_badgeMuted = muted;
	const auto width = badge.isEmpty()
		? 0
		: std::max(_st.badgeHeight, _badge.maxWidth() + 2 * _st.badgeSkip);
	if (_iconCacheBadgeWidth != width) {
		_iconCacheBadgeWidth = width;
		_iconCache = _iconCacheActive = QImage();
	}
	accessibilityNameChanged();
	update();
}

void SideBarButton::setIconOverride(
		const style::icon *iconOverride,
		const style::icon *iconOverrideActive) {
	_iconOverride = iconOverride;
	_iconOverrideActive = iconOverrideActive;
	update();
}

void SideBarButton::setLocked(bool locked) {
	if (_lock.locked == locked) {
		return;
	}
	_lock.locked = locked;
	_iconCache = _iconCacheActive = QImage();
	const auto charFiller = QChar('l');
	const auto count = std::ceil(st::sideBarButtonLockSize.width()
		/ float(_st.style.font->width(charFiller)));
	const auto filler = QString().fill(charFiller, count);
	auto result = TextWithEntities();
	if (_lock.locked) {
		result.append(filler);
	}
	const auto len = _text.length();
	result.append(_text.toTextWithEntities({
		ushort(_lock.locked ? 0 : count),
		ushort(len),
	}));
	_text.setMarkedText(_st.style, result, kMarkupTextOptions, _context);
	update();
}

bool SideBarButton::locked() const {
	return _lock.locked;
}

void SideBarButton::setShowIcon(bool shown) {
	if (_showIcon == shown) {
		return;
	}
	_showIcon = shown;
	update();
}

void SideBarButton::setShowText(bool shown) {
	if (_showText == shown) {
		return;
	}
	_showText = shown;
	_iconCache = _iconCacheActive = QImage();
	if (const auto current = width()) {
		resizeToWidth(current);
	}
	update();
}

int SideBarButton::resizeGetHeight(int newWidth) {
	auto result = _st.minHeight;
	if (!_showText) {
		return result;
	}
	const auto text = std::min(
		_text.countHeight(newWidth - _st.textSkip * 2),
		_st.style.font->height * kMaxLabelLines);
	const auto add = text - _st.style.font->height;
	return result + std::max(add, 0);
}

void SideBarButton::paintEvent(QPaintEvent *e) {
	auto p = Painter(this);
	const auto clip = e->rect();

	const auto &bg = _active ? _st.textBgActive : _st.textBg;
	if (TriangleGramUiSettings::isModernUi()
		&& width() > style::ConvertScale(24)
		&& height() > style::ConvertScale(16)) {
		p.fillRect(clip, _st.textBg);
		const auto hInset = style::ConvertScale(6);
		const auto vInset = style::ConvertScale(3);
		const auto tile = rect().marginsRemoved(
			QMargins(hInset, vInset, hInset, vInset));
		const auto radius = style::ConvertScale(12);
		const auto isDark = (_st.textBg->c.lightness() < 128);
		if (_active) {
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(0, 0, 0, isDark ? 24 : 14));
			p.drawRoundedRect(
				QRectF(tile).adjusted(-0.5, 1.0, 0.5, 2.2),
				radius + 0.5,
				radius + 0.5);

			auto grad = QLinearGradient(tile.left(), tile.top(), tile.left(), tile.bottom());
			const auto baseC = _st.textBgActive->c;
			grad.setColorAt(0., isDark ? baseC.lighter(118) : baseC.lighter(104));
			grad.setColorAt(1., baseC);
			p.setBrush(grad);
			p.drawRoundedRect(tile, radius, radius);

			auto rim = QLinearGradient(tile.topLeft(), tile.bottomRight());
			if (isDark) {
				rim.setColorAt(0., QColor(255, 255, 255, 92));
				rim.setColorAt(0.45, QColor(255, 255, 255, 22));
				rim.setColorAt(1., QColor(255, 255, 255, 64));
			} else {
				rim.setColorAt(0., QColor(255, 255, 255, 225));
				rim.setColorAt(0.5, QColor(0, 0, 0, 14));
				rim.setColorAt(1., QColor(255, 255, 255, 185));
			}
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(rim, 1.05));
			p.drawRoundedRect(
				QRectF(tile).adjusted(0.5, 0.5, -0.5, -0.5),
				std::max(0.5, radius - 0.5),
				std::max(0.5, radius - 0.5));
		} else if (isOver() || isDown()) {
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			auto hover = _st.textFg->c;
			hover.setAlpha(isDown() ? 32 : 20);
			p.setBrush(hover);
			p.drawRoundedRect(tile, radius, radius);
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(
				isDark ? QColor(255, 255, 255, 30) : QColor(15, 23, 42, 16),
				1.));
			p.drawRoundedRect(
				QRectF(tile).adjusted(0.5, 0.5, -0.5, -0.5),
				std::max(0.5, radius - 0.5),
				std::max(0.5, radius - 0.5));
		}
		p.save();
		auto clipPath = QPainterPath();
		clipPath.addRoundedRect(QRectF(tile), radius, radius);
		p.setClipPath(clipPath);
		RippleButton::paintRipple(p, 0, 0);
		p.restore();
	} else {
		p.fillRect(clip, bg);
		RippleButton::paintRipple(p, 0, 0);
	}

	if (_lock.locked) {
		p.setOpacity(kPremiumLockedOpacity);
	}

	if (_showIcon) {
		const auto &icon = computeIcon();
		const auto x = iconLeft();
		const auto y = iconTop();
		if (_iconCacheBadgeWidth || (_lock.locked && !_showText)) {
			validateIconCache();
			p.drawImage(x, y, _active ? _iconCacheActive : _iconCache);
		} else {
			icon.paint(p, x, y, width());
		}
	}
	if (_showText) {
		p.setPen(_active ? _st.textFgActive : _st.textFg);
		_text.draw(p, {
			.position = { _st.textSkip, _st.textTop },
			.availableWidth = (width() - 2 * _st.textSkip),
			.align = style::al_top,
			.pausedEmoji = _paused && _paused(),
			.elisionLines = kMaxLabelLines,
		});
	}

	if (_iconCacheBadgeWidth) {
		const auto desiredLeft = width() / 2 + _st.badgePosition.x();
		const auto x = std::min(
			desiredLeft,
			width() - _iconCacheBadgeWidth - st::defaultScrollArea.width);
		const auto y = _st.badgePosition.y();

		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(_active
			? (_badgeMuted ? _st.badgeBgMutedActive : _st.badgeBgActive)
			: (_badgeMuted ? _st.badgeBgMuted : _st.badgeBg));
		const auto r = _st.badgeHeight / 2;
		p.drawRoundedRect(x, y, _iconCacheBadgeWidth, _st.badgeHeight, r, r);

		p.setPen(_st.badgeFg);
		_badge.draw(
			p,
			x + (_iconCacheBadgeWidth - _badge.maxWidth()) / 2,
			y + (_st.badgeHeight - _st.badgeStyle.font->height) / 2,
			width());
	}

	if (_lock.locked) {
		validateLockIconCache();

		const auto &icon = _active ? _lock.iconCacheActive : _lock.iconCache;
		const auto size = icon.size() / style::DevicePixelRatio();
		if (_showText) {
			const auto lineWidths = _text.countLineWidths(
				width() - 2 * _st.textSkip,
				{ .reserve = kMaxLabelLines });
			if (lineWidths.empty()) {
				return;
			}
			p.translate(
				(width() - lineWidths.front()) / 2.,
				_st.textTop + (_st.style.font->height - size.height()) / 2.);
			p.setOpacity(1.);
			p.fillRect(QRect(QPoint(), size), bg);
			p.setOpacity(kPremiumLockedOpacity);
			p.translate(-_st.style.font->spacew / 2., 0);
		} else {
			const auto &folder = computeIcon();
			const auto shift = st::sideBarButtonLockCornerShift;
			p.translate(
				iconLeft() + folder.width() - shift - size.width() / 2,
				iconTop() + folder.height() - shift - size.height() / 2);
		}
		p.drawImage(0, 0, icon);
	}
}

const style::icon &SideBarButton::computeIcon() const {
	return _active
		? (_iconOverrideActive
			? *_iconOverrideActive
			: !_st.iconActive.empty()
			? _st.iconActive
			: _iconOverride
			? *_iconOverride
			: _st.icon)
		: _iconOverride
		? *_iconOverride
		: _st.icon;
}

int SideBarButton::iconLeft() const {
	return (_st.iconPosition.x() < 0)
		? (width() - computeIcon().width()) / 2
		: _st.iconPosition.x();
}

int SideBarButton::iconTop() const {
	return (_st.iconPosition.y() < 0)
		? (height() - computeIcon().height()) / 2
		: _st.iconPosition.y();
}

void SideBarButton::validateIconCache() {
	Expects(_st.iconPosition.x() < 0);

	if (!(_active ? _iconCacheActive : _iconCache).isNull()) {
		return;
	}
	const auto &icon = computeIcon();
	auto image = QImage(
		icon.size() * style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(style::DevicePixelRatio());
	image.fill(Qt::transparent);
	{
		auto p = QPainter(&image);
		icon.paint(p, 0, 0, icon.width());
		p.setCompositionMode(QPainter::CompositionMode_Source);
		auto hq = PainterHighQualityEnabler(p);
		if (_iconCacheBadgeWidth) {
			p.setBrush(Qt::transparent);
			auto pen = QPen(Qt::transparent);
			pen.setWidth(2 * _st.badgeStroke);
			p.setPen(pen);
			const auto desiredLeft = (width() / 2) + _st.badgePosition.x();
			const auto pillLeft = std::min(
				desiredLeft,
				width() - _iconCacheBadgeWidth - st::defaultScrollArea.width);
			const auto x = pillLeft - iconLeft();
			const auto y = _st.badgePosition.y() - iconTop();
			const auto r = _st.badgeHeight / 2.;
			p.drawRoundedRect(
				x,
				y,
				_iconCacheBadgeWidth,
				_st.badgeHeight,
				r,
				r);
		}
		if (_lock.locked && !_showText) {
			p.setPen(Qt::NoPen);
			p.setBrush(Qt::transparent);
			const auto shift = st::sideBarButtonLockCornerShift;
			const auto radius = (st::sideBarButtonLockSize.height() / 2)
				+ _st.badgeStroke;
			p.drawEllipse(
				QPoint(icon.width() - shift, icon.height() - shift),
				radius,
				radius);
		}
	}
	(_active ? _iconCacheActive : _iconCache) = std::move(image);
}

void SideBarButton::validateLockIconCache() {
	if (!(_active ? _lock.iconCacheActive : _lock.iconCache).isNull()) {
		return;
	}
	(_active ? _lock.iconCacheActive : _lock.iconCache)
		= SideBarLockIcon(_st.textFg);
}

QImage SideBarLockIcon(const style::color &fg) {
	const auto &size = st::sideBarButtonLockSize;
	const auto arcPen = QPen(
		fg,
		st::sideBarButtonLockPenWidth
			/ float64(st::sideBarButtonLockPenWidthDivider),
		Qt::SolidLine,
		Qt::SquareCap,
		Qt::RoundJoin);
	auto image = QImage(
		size * style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(style::DevicePixelRatio());
	image.fill(Qt::transparent);
	{
		auto p = QPainter(&image);
		auto hq = PainterHighQualityEnabler(p);

		const auto &arcOffset = st::sideBarButtonLockArcOffset;
		const auto arcWidth = size.width() - arcOffset * 2;
		const auto &arcHeight = st::sideBarButtonLockArcHeight;

		const auto blockRectWidth = size.width();
		const auto blockRectHeight = st::sideBarButtonLockBlockHeight;
		const auto blockRectTop = size.height() - blockRectHeight;

		const auto blockRect = QRectF(
			(size.width() - blockRectWidth) / 2,
			blockRectTop,
			blockRectWidth,
			blockRectHeight);
		const auto lineHeight = -(blockRect.y() - arcHeight)
			+ arcPen.width() / 2.;

		p.setPen(Qt::NoPen);
		p.setBrush(fg);
		{
			p.drawRoundedRect(blockRect, 2, 2);
		}

		p.translate(size.width() - arcOffset, blockRect.y());

		p.setPen(arcPen);
		const auto rLine = QLineF(0, 0, 0, lineHeight);
		const auto lLine = rLine.translated(-arcWidth, 0);
		p.drawLine(rLine);
		p.drawLine(lLine);

		p.drawArc(
			-arcWidth,
			-arcHeight - arcPen.width() / 2.,
			arcWidth,
			arcHeight * 2,
			0,
			180 * 16);
	}
	return image;
}

}
