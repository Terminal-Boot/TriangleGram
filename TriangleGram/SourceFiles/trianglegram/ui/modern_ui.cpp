#include "trianglegram/ui/modern_ui.h"

#include "mainwidget.h"
#include "styles/style_chat.h"
#include "trianglegram/trianglegram_ui_settings.h"
#include "ui/painter.h"
#include "ui/style/style_core_direction.h"
#include "window/section_widget.h"
#include "window/window_session_controller.h"

#include <QtGui/QLinearGradient>
#include <QtGui/QPainterPath>
#include <algorithm>
#include <array>
#include <cmath>

namespace TriangleGram::ModernUi {
namespace {

struct CapturedBackdrop {
	QImage raw;
	QImage soft;
	QRect sample;
	int dpr = 1;
	bool valid = false;
};

[[nodiscard]] inline uchar ClampByte(float v) {
	return uchar(std::clamp(int(v + 0.5f), 0, 255));
}

void BoxBlurHorizontal(const QImage &src, QImage &dst, int radius) {
	const auto w = src.width();
	const auto h = src.height();
	const auto span = radius * 2 + 1;
	for (auto y = 0; y < h; ++y) {
		const auto *srow = reinterpret_cast<const QRgb*>(src.constScanLine(y));
		auto *drow = reinterpret_cast<QRgb*>(dst.scanLine(y));
		auto sr = 0;
		auto sg = 0;
		auto sb = 0;
		for (auto i = -radius; i <= radius; ++i) {
			const auto px = srow[std::clamp(i, 0, w - 1)];
			sr += qRed(px);
			sg += qGreen(px);
			sb += qBlue(px);
		}
		for (auto x = 0; x < w; ++x) {
			drow[x] = qRgb(sr / span, sg / span, sb / span);
			const auto addPx = srow[std::min(x + radius + 1, w - 1)];
			const auto subPx = srow[std::max(x - radius, 0)];
			sr += qRed(addPx) - qRed(subPx);
			sg += qGreen(addPx) - qGreen(subPx);
			sb += qBlue(addPx) - qBlue(subPx);
		}
	}
}

void BoxBlurVertical(const QImage &src, QImage &dst, int radius) {
	const auto w = src.width();
	const auto h = src.height();
	const auto span = radius * 2 + 1;
	const auto strideSrc = src.bytesPerLine() / int(sizeof(QRgb));
	const auto strideDst = dst.bytesPerLine() / int(sizeof(QRgb));
	const auto *sbase = reinterpret_cast<const QRgb*>(src.constBits());
	auto *dbase = reinterpret_cast<QRgb*>(dst.bits());
	for (auto x = 0; x < w; ++x) {
		auto sr = 0;
		auto sg = 0;
		auto sb = 0;
		for (auto i = -radius; i <= radius; ++i) {
			const auto px = sbase[std::clamp(i, 0, h - 1) * strideSrc + x];
			sr += qRed(px);
			sg += qGreen(px);
			sb += qBlue(px);
		}
		for (auto y = 0; y < h; ++y) {
			dbase[y * strideDst + x] = qRgb(sr / span, sg / span, sb / span);
			const auto addPx = sbase[std::min(y + radius + 1, h - 1) * strideSrc + x];
			const auto subPx = sbase[std::max(y - radius, 0) * strideSrc + x];
			sr += qRed(addPx) - qRed(subPx);
			sg += qGreen(addPx) - qGreen(subPx);
			sb += qBlue(addPx) - qBlue(subPx);
		}
	}
}

[[nodiscard]] QImage BuildCrystalSoftBlur(const QImage &raw, int dpr, bool isDark) {
	const auto step = std::max(2, style::ConvertScale(3)) * dpr;
	const auto w = (raw.width() + step - 1) / step;
	const auto h = (raw.height() + step - 1) / step;
	auto out = raw.scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
	auto tmp = QImage(w, h, QImage::Format_RGB32);
	if (out.isNull() || tmp.isNull()) {
		return {};
	}
	out.setDevicePixelRatio(1.);
	BoxBlurHorizontal(out, tmp, 1);
	BoxBlurVertical(tmp, out, 1);
	BoxBlurHorizontal(out, tmp, 1);
	BoxBlurVertical(tmp, out, 1);

	const auto satBoost = isDark ? 1.12f : 1.08f;
	for (auto y = 0; y < h; ++y) {
		auto *row = reinterpret_cast<QRgb*>(out.scanLine(y));
		for (auto x = 0; x < w; ++x) {
			const auto px = row[x];
			const auto cr = float(qRed(px));
			const auto cg = float(qGreen(px));
			const auto cb = float(qBlue(px));
			const auto luma = 0.299f * cr + 0.587f * cg + 0.114f * cb;
			row[x] = qRgb(
				ClampByte(luma + (cr - luma) * satBoost),
				ClampByte(luma + (cg - luma) * satBoost),
				ClampByte(luma + (cb - luma) * satBoost));
		}
	}
	return out;
}

inline void SampleBilinearRgb(
		const QImage &img,
		float fx,
		float fy,
		float &outR,
		float &outG,
		float &outB) {
	const auto w = img.width();
	const auto h = img.height();
	const auto cx = std::clamp(fx, 0.f, float(w - 1));
	const auto cy = std::clamp(fy, 0.f, float(h - 1));
	const auto x0 = int(cx);
	const auto y0 = int(cy);
	const auto x1 = std::min(x0 + 1, w - 1);
	const auto y1 = std::min(y0 + 1, h - 1);
	const auto tx = cx - float(x0);
	const auto ty = cy - float(y0);
	const auto *r0 = reinterpret_cast<const QRgb*>(img.constScanLine(y0));
	const auto *r1 = reinterpret_cast<const QRgb*>(img.constScanLine(y1));
	const auto c00 = r0[x0];
	const auto c10 = r0[x1];
	const auto c01 = r1[x0];
	const auto c11 = r1[x1];
	const auto w00 = (1.f - tx) * (1.f - ty);
	const auto w10 = tx * (1.f - ty);
	const auto w01 = (1.f - tx) * ty;
	const auto w11 = tx * ty;
	outR = qRed(c00) * w00 + qRed(c10) * w10 + qRed(c01) * w01 + qRed(c11) * w11;
	outG = qGreen(c00) * w00 + qGreen(c10) * w10 + qGreen(c01) * w01 + qGreen(c11) * w11;
	outB = qBlue(c00) * w00 + qBlue(c10) * w10 + qBlue(c01) * w01 + qBlue(c11) * w11;
}

[[nodiscard]] CapturedBackdrop CaptureBackdrop(
		not_null<Window::SessionController*> controller,
		not_null<QWidget*> widget,
		QRect rect,
		QColor baseColor,
		const BackdropPainter &paintBackdrop) {
	auto out = CapturedBackdrop();
	if (rect.isEmpty()) {
		return out;
	}
	const auto content = controller->content();
	auto section = widget.get();
	if (content->isAncestorOf(widget)) {
		while (section->parentWidget() != content) {
			section = section->parentWidget();
		}
	}
	const auto widgetInSection = (widget == section)
		? QPoint()
		: widget->mapTo(section, QPoint());
	const auto wallpaperOrigin = widgetInSection
		- QPoint(0, content->backgroundFromY());
	const auto wallpaperSize = QSize(section->width(), content->height());

	const auto dpr = std::max(1, style::DevicePixelRatio());
	const auto padding = style::ConvertScale(14);
	const auto sample = rect.adjusted(-padding, -padding, padding, padding);
	auto raw = QImage(sample.size() * dpr, QImage::Format_RGB32);
	if (raw.isNull()) {
		return out;
	}
	raw.setDevicePixelRatio(dpr);
	raw.fill(baseColor.rgb());
	{
		auto backdrop = Painter(&raw);
		auto hq = PainterHighQualityEnabler(backdrop);
		backdrop.translate(-sample.topLeft());
		if (!wallpaperSize.isEmpty()) {
			backdrop.save();
			backdrop.translate(-wallpaperOrigin);
			Window::SectionWidget::PaintBackground(
				backdrop,
				controller->currentChatTheme(),
				wallpaperSize,
				sample.translated(wallpaperOrigin),
				true);
			backdrop.restore();
		}
		if (paintBackdrop) {
			paintBackdrop(backdrop, sample);
		}
	}

	const auto isDark = (baseColor.lightness() < 128);
	out.soft = BuildCrystalSoftBlur(raw, dpr, isDark);
	out.raw = std::move(raw);
	out.sample = sample;
	out.dpr = dpr;
	out.valid = !out.soft.isNull();
	return out;
}

[[nodiscard]] QImage BuildLiquidGlassImage(
		const CapturedBackdrop &cap,
		QRect rect,
		int radius,
		QColor baseColor) {
	if (rect.isEmpty() || cap.soft.isNull()) {
		return QImage();
	}
	const auto scaleX = float(cap.soft.width()) / cap.sample.width();
	const auto scaleY = float(cap.soft.height()) / cap.sample.height();
	const auto scale = std::min(scaleX, scaleY);
	const auto gw = std::max(1, qRound(rect.width() * scaleX));
	const auto gh = std::max(1, qRound(rect.height() * scaleY));
	const auto sharpX = float(cap.raw.width()) / cap.soft.width();
	const auto sharpY = float(cap.raw.height()) / cap.soft.height();
	auto glass = QImage(gw, gh, QImage::Format_RGB32);
	if (glass.isNull()) {
		return glass;
	}

	const auto isDark = (baseColor.lightness() < 128);
	const auto compact = (rect.width() <= 2 * rect.height());
	const auto tintAlpha = compact
		? (isDark ? 0.42f : 0.54f)
		: (isDark ? 0.56f : 0.66f);
	const auto tintR = isDark ? (float(baseColor.red()) * 0.30f + 15.f * 0.70f) : 255.f;
	const auto tintG = isDark ? (float(baseColor.green()) * 0.30f + 16.f * 0.70f) : 255.f;
	const auto tintB = isDark ? (float(baseColor.blue()) * 0.30f + 20.f * 0.70f) : 255.f;
	const auto invTint = 1.f - tintAlpha;

	const auto offX = qRound((rect.x() - cap.sample.x()) * scaleX);
	const auto offY = qRound((rect.y() - cap.sample.y()) * scaleY);

	const auto cx = float(gw) * 0.5f;
	const auto cy = float(gh) * 0.5f;
	const auto halfW = cx;
	const auto halfH = cy;
	const auto r = std::clamp(radius * scale, 0.5f, std::min(halfW, halfH));
	const auto bevel = std::min(
		std::min(halfW, halfH) * 0.54f,
		style::ConvertScale(12) * scale);
	const auto maxDisp = std::min(
		style::ConvertScale(8) * scale,
		float(std::min(offX, offY)) * 0.85f);

	for (auto y = 0; y < gh; ++y) {
		auto *dst = reinterpret_cast<QRgb*>(glass.scanLine(y));
		const auto py = float(y) + 0.5f;
		const auto dy = py - cy;
		const auto ay = std::abs(dy) - (halfH - r);
		const auto sy = offY + y;
		const auto *softRow = (sy >= 0 && sy < cap.soft.height())
			? reinterpret_cast<const QRgb*>(cap.soft.constScanLine(sy))
			: nullptr;

		for (auto x = 0; x < gw; ++x) {
			const auto px = float(x) + 0.5f;
			const auto dx = px - cx;
			const auto ax = std::abs(dx) - (halfW - r);

			float distIn = 0.f;
			float nx = 0.f;
			float ny = 0.f;
			if (ax > 0.f && ay > 0.f) {
				const auto len = std::sqrt(ax * ax + ay * ay);
				distIn = r - len;
				if (len > 1e-4f) {
					const auto inv = 1.f / len;
					nx = (dx >= 0.f ? 1.f : -1.f) * ax * inv;
					ny = (dy >= 0.f ? 1.f : -1.f) * ay * inv;
				}
			} else if (ax >= ay) {
				distIn = r - ax;
				nx = (dx >= 0.f) ? 1.f : -1.f;
			} else {
				distIn = r - ay;
				ny = (dy >= 0.f) ? 1.f : -1.f;
			}

			if (distIn >= bevel || maxDisp <= 0.5f) {
				const auto sx = std::clamp(offX + x, 0, cap.soft.width() - 1);
				const auto pxSoft = softRow ? softRow[sx] : baseColor.rgb();
				const auto cr = float(qRed(pxSoft)) * invTint + tintR * tintAlpha;
				const auto cg = float(qGreen(pxSoft)) * invTint + tintG * tintAlpha;
				const auto cb = float(qBlue(pxSoft)) * invTint + tintB * tintAlpha;
				dst[x] = qRgb(ClampByte(cr), ClampByte(cg), ClampByte(cb));
				continue;
			}

			const auto t = std::clamp(1.f - distIn / bevel, 0.f, 1.f);
			const auto bend = t * t * (2.f - t);
			const auto disp = bend * maxDisp;
			const auto clarity = bend * 0.48f;
			const auto invClarity = 1.f - clarity;
			const auto fx = float(offX + x);
			const auto fy = float(offY + y);

			float br = 0.f, bg = 0.f, bb = 0.f;
			float rr = 0.f, rg = 0.f, rb = 0.f;
			const auto sampleX = fx - nx * disp;
			const auto sampleY = fy - ny * disp;
			SampleBilinearRgb(cap.soft, sampleX, sampleY, br, bg, bb);
			const auto rx = (sampleX + 0.5f) * sharpX - 0.5f;
			const auto ry = (sampleY + 0.5f) * sharpY - 0.5f;
			SampleBilinearRgb(cap.raw, rx, ry, rr, rg, rb);
			if (t > 0.65f) {
				const auto shift = disp * (t - 0.65f) * 0.14f;
				float u = 0.f, v = 0.f;
				SampleBilinearRgb(cap.raw, rx - nx * shift * sharpX, ry - ny * shift * sharpY, rr, u, v);
				SampleBilinearRgb(cap.raw, rx + nx * shift * sharpX, ry + ny * shift * sharpY, u, v, rb);
			}
			auto cr = br * invClarity + rr * clarity;
			auto cg = bg * invClarity + rg * clarity;
			auto cb = bb * invClarity + rb * clarity;

			const auto edgeTint = tintAlpha * (1.f - bend * 0.42f);
			const auto invEdgeTint = 1.f - edgeTint;
			cr = cr * invEdgeTint + tintR * edgeTint;
			cg = cg * invEdgeTint + tintG * edgeTint;
			cb = cb * invEdgeTint + tintB * edgeTint;

			if (t > 0.64f) {
				const auto edgeT = (t - 0.64f) / 0.36f;
				const auto lightTL = std::max(0.f, -(nx * 0.62f + ny * 0.78f));
				const auto lightBR = std::max(0.f, (nx * 0.56f + ny * 0.83f));
				const auto caustic = edgeT * edgeT
					* (lightTL * (isDark ? 0.18f : 0.38f)
						+ lightBR * (isDark ? 0.09f : 0.22f)
						+ (isDark ? 0.03f : 0.08f));
				cr += (255.f - cr) * caustic;
				cg += (255.f - cg) * caustic;
				cb += (255.f - cb) * caustic;
			}

			dst[x] = qRgb(ClampByte(cr), ClampByte(cg), ClampByte(cb));
		}
	}

	return glass;
}

void PaintCapsuleShadow(
		QPainter &p,
		QRect rect,
		int radius,
		QColor baseColor) {
	const auto isDark = (baseColor.lightness() < 128);
	const auto rf = QRectF(rect);
	const auto rad = double(std::min(radius, std::min(rect.width(), rect.height()) / 2));
	p.save();
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	const auto layers = std::array<std::pair<double, int>, 3>{
		std::pair{ 4.5, isDark ? 8 : 6 },
		std::pair{ 2.4, isDark ? 16 : 11 },
		std::pair{ 1.0, isDark ? 26 : 15 },
	};
	for (const auto &[dy, alpha] : layers) {
		const auto spread = dy * 0.35;
		p.setBrush(QColor(0, 0, 0, alpha));
		p.drawRoundedRect(
			rf.adjusted(-spread, dy * 0.25, spread, dy),
			rad + spread,
			rad + spread);
	}
	p.restore();
}

void PaintCapsuleChrome(
		QPainter &p,
		QRect rect,
		int radius,
		QColor baseColor) {
	const auto isDark = (baseColor.lightness() < 128);
	const auto rf = QRectF(rect);
	const auto rad = double(std::min(radius, std::min(rect.width(), rect.height()) / 2));

	p.save();
	auto hq = PainterHighQualityEnabler(p);
	p.setBrush(Qt::NoBrush);
	if (!isDark) {
		p.setPen(QPen(QColor(0, 0, 0, 16), 1.));
		p.drawRoundedRect(
			rf.adjusted(.5, .5, -.5, -.5),
			std::max(0.5, rad - .5),
			std::max(0.5, rad - .5));
	}
	auto sheen = QLinearGradient(rf.topLeft(), rf.bottomLeft());
	sheen.setColorAt(0., QColor(255, 255, 255, isDark ? 19 : 46));
	sheen.setColorAt(0.42, QColor(255, 255, 255, 0));
	sheen.setColorAt(1., QColor(0, 0, 0, isDark ? 9 : 6));
	p.setBrush(sheen);
	auto rimGrad = QLinearGradient(rf.topLeft(), rf.bottomRight());
	if (isDark) {
		rimGrad.setColorAt(0.00, QColor(255, 255, 255, 96));
		rimGrad.setColorAt(0.22, QColor(255, 255, 255, 42));
		rimGrad.setColorAt(0.50, QColor(255, 255, 255, 20));
		rimGrad.setColorAt(0.78, QColor(255, 255, 255, 40));
		rimGrad.setColorAt(1.00, QColor(255, 255, 255, 72));
	} else {
		rimGrad.setColorAt(0.00, QColor(255, 255, 255, 245));
		rimGrad.setColorAt(0.28, QColor(255, 255, 255, 155));
		rimGrad.setColorAt(0.52, QColor(255, 255, 255, 115));
		rimGrad.setColorAt(0.80, QColor(255, 255, 255, 175));
		rimGrad.setColorAt(1.00, QColor(255, 255, 255, 230));
	}
	const auto inset = isDark ? 0.5 : 1.0;
	p.setPen(QPen(rimGrad, 1.));
	p.drawRoundedRect(
		rf.adjusted(inset, inset, -inset, -inset),
		std::max(0.5, rad - inset),
		std::max(0.5, rad - inset));
	p.restore();
}

void PaintLiquidGlassCapsule(
		QPainter &p,
		const CapturedBackdrop &cap,
		QRect rect,
		int radius,
		QColor baseColor) {
	if (rect.isEmpty()) {
		return;
	}
	const auto rad = std::min(radius, std::min(rect.width(), rect.height()) / 2);
	PaintCapsuleShadow(p, rect, rad, baseColor);

	auto glass = cap.valid
		? BuildLiquidGlassImage(cap, rect, rad, baseColor)
		: QImage();

	p.save();
	auto hq = PainterHighQualityEnabler(p);
	auto path = QPainterPath();
	path.addRoundedRect(QRectF(rect), rad, rad);
	p.setClipPath(path, Qt::IntersectClip);
	if (!glass.isNull()) {
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		p.drawImage(rect, glass);
	} else {
		p.fillRect(rect, baseColor);
	}
	p.restore();

	PaintCapsuleChrome(p, rect, rad, baseColor);
}

void PaintSharpBackdrop(
		QPainter &p,
		const CapturedBackdrop &cap,
		QRect rect,
		QColor baseColor,
		bool topVignette) {
	if (!cap.valid || rect.isEmpty()) {
		p.fillRect(rect, baseColor);
		return;
	}
	const auto dpr = cap.dpr;
	const auto srcRect = QRect((rect.topLeft() - cap.sample.topLeft()) * dpr, rect.size() * dpr);
	p.drawImage(rect, cap.raw, srcRect);
	if (topVignette) {
		const auto isDark = (baseColor.lightness() < 128);
		auto fade = QLinearGradient(rect.left(), rect.top(), rect.left(), rect.top() + style::ConvertScale(16));
		auto edge = baseColor;
		edge.setAlpha(isDark ? 64 : 52);
		auto clear = baseColor;
		clear.setAlpha(0);
		fade.setColorAt(0.0, edge);
		fade.setColorAt(1.0, clear);
		p.fillRect(QRect(rect.x(), rect.y(), rect.width(), std::min(rect.height(), style::ConvertScale(16))), fade);
	}
}

void PaintFrostedRectBar(
		QPainter &p,
		const CapturedBackdrop &cap,
		QRect rect,
		QColor baseColor,
		bool topEdge) {
	if (rect.isEmpty()) {
		return;
	}
	if (!cap.valid) {
		p.fillRect(rect, baseColor);
		return;
	}
	const auto isDark = (baseColor.lightness() < 128);
	const auto sx = double(cap.soft.width()) / cap.sample.width();
	const auto sy = double(cap.soft.height()) / cap.sample.height();
	const auto srcRect = QRectF(
		(rect.x() - cap.sample.x()) * sx,
		(rect.y() - cap.sample.y()) * sy,
		rect.width() * sx,
		rect.height() * sy);
	p.save();
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.drawImage(QRectF(rect), cap.soft, srcRect);
	auto tint = isDark ? QColor(16, 17, 21) : QColor(255, 255, 255);
	tint.setAlpha(isDark ? 120 : 148);
	p.fillRect(rect, tint);
	const auto rimY = topEdge ? rect.bottom() : rect.top();
	p.fillRect(
		rect.x(),
		rimY,
		rect.width(),
		1,
		isDark ? QColor(255, 255, 255, 36) : QColor(0, 0, 0, 20));
	p.restore();
}

}

void PaintFrostedTopBar(
		QPainter &p,
		not_null<Window::SessionController*> controller,
		not_null<QWidget*> widget,
		QRect rect,
		const BackdropPainter &paintBackdrop,
		const std::vector<QRect> &pills) {
	if (rect.isEmpty()) {
		return;
	}
	const auto color = st::topBarBg->c;
	const auto cap = CaptureBackdrop(controller, widget, rect, color, paintBackdrop);
	if (!pills.empty()) {
		PaintSharpBackdrop(p, cap, rect, color, true);
		for (const auto &pill : pills) {
			if (!pill.isEmpty()) {
				PaintLiquidGlassCapsule(p, cap, pill, pill.height() / 2, color);
			}
		}
	} else if (rect.width() > style::ConvertScale(160) && rect.height() >= style::ConvertScale(36)) {
		PaintSharpBackdrop(p, cap, rect, color, true);
		const auto hInset = style::ConvertScale(8);
		const auto vInset = style::ConvertScale(2);
		const auto pill = rect.adjusted(hInset, vInset, -hInset, -vInset);
		PaintLiquidGlassCapsule(p, cap, pill, pill.height() / 2, color);
	} else {
		PaintFrostedRectBar(p, cap, rect, color, true);
	}
}

void PaintFloatingCard(
		QPainter &p,
		QRect rect,
		int radius,
		QColor baseColor) {
	if (rect.isEmpty()) {
		return;
	}
	const auto rad = std::min(radius, std::min(rect.width(), rect.height()) / 2);
	PaintCapsuleShadow(p, rect, rad, baseColor);
	p.save();
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(baseColor);
	p.drawRoundedRect(QRectF(rect), rad, rad);
	p.restore();
	PaintCapsuleChrome(p, rect, rad, baseColor);
}

void PaintFloatingComposeSurface(
		QPainter &p,
		not_null<Window::SessionController*> controller,
		not_null<QWidget*> widget,
		QRect rect,
		int radius,
		QColor baseColor,
		const BackdropPainter &paintBackdrop) {
	if (rect.isEmpty()) {
		return;
	}
	if (TriangleGramUiSettings::isFrostedChatBars()) {
		const auto cap = CaptureBackdrop(controller, widget, rect, baseColor, paintBackdrop);
		PaintLiquidGlassCapsule(p, cap, rect, radius, baseColor);
	} else {
		PaintFloatingCard(p, rect, radius, baseColor);
	}
}

std::vector<std::pair<QRect, int>> ComposePills(
		QRect bar,
		int margin,
		QRect field,
		int sendWidth,
		int buttonHeight) {
	const auto width = bar.width();
	const auto gap = style::ConvertScale(8);
	const auto fieldStart = style::rtlrect(field, width).x() - style::ConvertScale(12);
	const auto middleStart = std::max(margin, fieldStart);
	const auto sendStart = width - margin - sendWidth;
	const auto middleEnd = sendStart - gap;
	const auto h = std::min(buttonHeight, bar.height());
	const auto y = bar.y() + bar.height() - h;
	auto result = std::vector<std::pair<QRect, int>>();
	if (middleEnd - middleStart < style::ConvertScale(40)) {
		result.emplace_back(bar.adjusted(margin, 0, -margin, 0), h / 2);
		return result;
	}
	const auto leftWidth = middleStart - gap - margin;
	if (leftWidth > 0) {
		result.emplace_back(
			style::rtlrect(margin, y, leftWidth, h, width),
			std::min(leftWidth, h) / 2);
	}
	result.emplace_back(
		style::rtlrect(middleStart, bar.y(), middleEnd - middleStart, bar.height(), width),
		h / 2);
	result.emplace_back(
		style::rtlrect(sendStart, y, sendWidth, h, width),
		std::min(sendWidth, h) / 2);
	return result;
}

void PaintFloatingComposePills(
		QPainter &p,
		not_null<Window::SessionController*> controller,
		not_null<QWidget*> widget,
		QRect backdropRect,
		const std::vector<std::pair<QRect, int>> &pills,
		QColor baseColor,
		const BackdropPainter &paintBackdrop) {
	if (backdropRect.isEmpty() || pills.empty()) {
		return;
	}
	if (TriangleGramUiSettings::isFrostedChatBars()) {
		const auto cap = CaptureBackdrop(controller, widget, backdropRect, baseColor, paintBackdrop);
		PaintSharpBackdrop(p, cap, backdropRect, baseColor, false);
		for (const auto &[rect, radius] : pills) {
			if (!rect.isEmpty()) {
				PaintLiquidGlassCapsule(p, cap, rect, radius, baseColor);
			}
		}
	} else {
		for (const auto &[rect, radius] : pills) {
			if (!rect.isEmpty()) {
				PaintFloatingCard(p, rect, radius, baseColor);
			}
		}
	}
}

void PaintFrostedBottomBar(
		QPainter &p,
		not_null<Window::SessionController*> controller,
		not_null<QWidget*> widget,
		QRect rect,
		QColor baseColor,
		const BackdropPainter &paintBackdrop) {
	if (rect.isEmpty()) {
		return;
	}
	const auto cap = CaptureBackdrop(controller, widget, rect, baseColor, paintBackdrop);
	PaintFrostedRectBar(p, cap, rect, baseColor, false);
}

void PaintFrostedMiniPlayer(
		QPainter &p,
		QRect rect,
		QColor baseColor) {
	if (rect.isEmpty()) {
		return;
	}
	const auto isDark = (baseColor.lightness() < 128);
	p.save();
	auto hq = PainterHighQualityEnabler(p);
	auto bgGrad = QLinearGradient(rect.left(), rect.top(), rect.left(), rect.bottom());
	auto topC = isDark ? baseColor.lighter(110) : baseColor.lighter(102);
	auto botC = isDark ? baseColor.darker(104) : baseColor;
	bgGrad.setColorAt(0., topC);
	bgGrad.setColorAt(1., botC);
	p.fillRect(rect, bgGrad);
	p.fillRect(
		rect.x(),
		rect.top(),
		rect.width(),
		1,
		isDark ? QColor(255, 255, 255, 26) : QColor(255, 255, 255, 180));
	p.fillRect(
		rect.x(),
		rect.bottom(),
		rect.width(),
		1,
		isDark ? QColor(255, 255, 255, 22) : QColor(0, 0, 0, 18));
	p.restore();
}

void PaintGlassChrome(
		QPainter &p,
		QRect rect,
		int radius,
		QColor baseColor,
		QColor accentRim) {
	if (rect.isEmpty()) {
		return;
	}
	const auto isDark = (baseColor.lightness() < 128);
	const auto rf = QRectF(rect);
	const auto rad = double(std::min(radius, std::min(rect.width(), rect.height()) / 2));

	p.save();
	auto hq = PainterHighQualityEnabler(p);
	p.setBrush(Qt::NoBrush);
	if (!isDark) {
		p.setPen(QPen(QColor(0, 0, 0, 14), 1.));
		p.drawRoundedRect(
			rf.adjusted(.5, .5, -.5, -.5),
			std::max(0.5, rad - .5),
			std::max(0.5, rad - .5));
	}
	auto rimGrad = QLinearGradient(rf.topLeft(), rf.bottomRight());
	if (accentRim.isValid() && accentRim.alpha() > 0) {
		auto a1 = accentRim;
		auto a2 = accentRim;
		auto a3 = accentRim;
		a1.setAlpha(isDark ? 190 : 180);
		a2.setAlpha(isDark ? 85 : 75);
		a3.setAlpha(isDark ? 145 : 135);
		rimGrad.setColorAt(0.00, a1);
		rimGrad.setColorAt(0.45, a2);
		rimGrad.setColorAt(1.00, a3);
	} else if (isDark) {
		rimGrad.setColorAt(0.00, QColor(255, 255, 255, 96));
		rimGrad.setColorAt(0.24, QColor(255, 255, 255, 34));
		rimGrad.setColorAt(0.52, QColor(255, 255, 255, 16));
		rimGrad.setColorAt(0.80, QColor(255, 255, 255, 34));
		rimGrad.setColorAt(1.00, QColor(255, 255, 255, 74));
	} else {
		rimGrad.setColorAt(0.00, QColor(255, 255, 255, 235));
		rimGrad.setColorAt(0.28, QColor(255, 255, 255, 145));
		rimGrad.setColorAt(0.52, QColor(255, 255, 255, 105));
		rimGrad.setColorAt(0.80, QColor(255, 255, 255, 165));
		rimGrad.setColorAt(1.00, QColor(255, 255, 255, 215));
	}
	const auto inset = isDark ? 0.55 : 1.0;
	p.setPen(QPen(rimGrad, accentRim.isValid() ? 1.25 : 1.05));
	p.drawRoundedRect(
		rf.adjusted(inset, inset, -inset, -inset),
		std::max(0.5, rad - inset),
		std::max(0.5, rad - inset));
	p.restore();
}

void PaintGlassPill(
		QPainter &p,
		QRect rect,
		int radius,
		QColor bgColor,
		bool elevated,
		QColor accentRim) {
	if (rect.isEmpty()) {
		return;
	}
	const auto rad = std::min(radius, std::min(rect.width(), rect.height()) / 2);
	const auto isDark = (bgColor.lightness() < 128);
	if (elevated) {
		PaintCapsuleShadow(p, rect, rad, bgColor);
	}
	p.save();
	auto hq = PainterHighQualityEnabler(p);
	auto grad = QLinearGradient(rect.left(), rect.top(), rect.left(), rect.bottom());
	auto topC = isDark ? bgColor.lighter(118) : QColor(255, 255, 255, 232);
	auto botC = isDark ? bgColor.darker(108) : bgColor.lighter(102);
	if (isDark) {
		topC.setAlpha(bgColor.alpha());
		botC.setAlpha(bgColor.alpha());
	}
	grad.setColorAt(0.0, topC);
	grad.setColorAt(1.0, botC);
	p.setPen(Qt::NoPen);
	p.setBrush(grad);
	p.drawRoundedRect(QRectF(rect), rad, rad);

	auto gloss = QLinearGradient(rect.left(), rect.top(), rect.left(), rect.top() + std::max(6, rect.height() / 2));
	gloss.setColorAt(0.0, QColor(255, 255, 255, isDark ? 20 : 110));
	gloss.setColorAt(1.0, QColor(255, 255, 255, 0));
	p.setBrush(gloss);
	p.drawRoundedRect(QRectF(rect), rad, rad);
	p.restore();

	PaintGlassChrome(p, rect, rad, bgColor, accentRim);
}

void PaintGlassDialogRow(
		QPainter &p,
		QRect pill,
		int radius,
		QColor bgColor,
		bool active,
		bool selected) {
	if (pill.isEmpty() || (!active && !selected)) {
		return;
	}
	const auto rad = std::min(radius, std::min(pill.width(), pill.height()) / 2);
	const auto isDark = (bgColor.lightness() < 128);
	if (active) {
		PaintGlassPill(p, pill, rad, bgColor, true);
		return;
	}
	p.save();
	auto hq = PainterHighQualityEnabler(p);
	auto grad = QLinearGradient(pill.left(), pill.top(), pill.left(), pill.bottom());
	grad.setColorAt(0.0, isDark ? bgColor.lighter(112) : bgColor.lighter(102));
	grad.setColorAt(1.0, bgColor);
	p.setPen(Qt::NoPen);
	p.setBrush(grad);
	p.drawRoundedRect(QRectF(pill), rad, rad);
	auto rim = QLinearGradient(pill.topLeft(), pill.bottomRight());
	if (isDark) {
		rim.setColorAt(0.0, QColor(255, 255, 255, 44));
		rim.setColorAt(0.5, QColor(255, 255, 255, 12));
		rim.setColorAt(1.0, QColor(255, 255, 255, 28));
	} else {
		rim.setColorAt(0.0, QColor(255, 255, 255, 190));
		rim.setColorAt(0.5, QColor(0, 0, 0, 12));
		rim.setColorAt(1.0, QColor(255, 255, 255, 150));
	}
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(rim, 1.));
	p.drawRoundedRect(QRectF(pill).adjusted(0.5, 0.5, -0.5, -0.5), std::max(0.5, rad - 0.5), std::max(0.5, rad - 0.5));
	p.restore();
}

}
