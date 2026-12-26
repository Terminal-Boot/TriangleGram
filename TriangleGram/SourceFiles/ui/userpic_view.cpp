#include "ui/userpic_view.h"

#include "ui/empty_userpic.h"
#include "ui/painter.h"
#include "ui/image/image_prepare.h"

#include <cmath>

#include "trianglegram/ui/trianglegram_userpic.h"


namespace Ui {
namespace {

constexpr auto kPeek = 0.3;
constexpr auto kCover = 0.5;
constexpr auto kPivotY = 0.75;
constexpr auto kCard1Scale = 0.82;
constexpr auto kCard1Angle = -9.;
constexpr auto kCard1Radius = 0.22;
constexpr auto kCard1Opacity = 0.5;
constexpr auto kCard2Scale = 0.7;
constexpr auto kCard2Angle = -16.;
constexpr auto kCard2Radius = 0.16;
constexpr auto kCard2Opacity = 0.3;
constexpr auto kGap = 0.02;

}

float64 ForumUserpicRadiusMultiplier() {
	return 0.3;
}

void PaintCommunityUserpicEffect(
		QPainter &p,
		CommunityUserpicEffect &cache,
		int x,
		int y,
		int size,
		QColor color) {
	if (size <= 0) {
		return;
	}
	const auto dpr = style::DevicePixelRatio();
	const auto version = style::PaletteVersion();
	const auto rgba = color.rgba();
	const auto peek = size * kPeek;
	const auto triState = TriangleGramUserpic::PackedState();
	const auto regenerate = cache.image.isNull()
		|| (cache.size != size)
		|| (cache.color != rgba)
		|| (cache.paletteVersion != version)
		|| (cache.dpr != dpr)
		|| (cache.triState != triState);
	if (regenerate) {
		cache.size = size;
		cache.color = rgba;
		cache.paletteVersion = version;
		cache.dpr = dpr;
		cache.triState = triState;

		const auto imageW = int(std::ceil((peek + size * kCover) * dpr));
		const auto imageH = int(std::ceil(size * dpr));
		if (cache.image.size() != QSize(imageW, imageH)) {
			cache.image = QImage(
				QSize(imageW, imageH),
				QImage::Format_ARGB32_Premultiplied);
		}
		cache.image.setDevicePixelRatio(dpr);
		cache.image.fill(Qt::transparent);

		auto q = QPainter(&cache.image);
		auto hq = PainterHighQualityEnabler(q);
		const auto gap = size * kGap;
		const auto rounding = TriangleGramUserpic::ShouldOverrideShape(
			Ui::PeerUserpicShape::Forum)
			? TriangleGramUserpic::ComputeRadiusF(size)
			: size * Ui::ForumUserpicRadiusMultiplier();

		const auto pivot = QPointF(peek, size * kPivotY);
		const auto card = [&](
				float64 scale,
				float64 round,
				float64 angle,
				float64 grow) {
			const auto side = size * scale;
			const auto radius = side * round;
			const auto top = pivot.y() - (side - radius);
			q.save();
			q.translate(pivot);
			q.rotate(angle);
			q.translate(-pivot);
			q.drawRoundedRect(
				QRectF(peek - grow, top - grow, side + 2 * grow, side + 2 * grow),
				radius + grow,
				radius + grow);
			q.restore();
		};

		q.setPen(Qt::NoPen);

		auto color2 = color;
		color2.setAlphaF(color.alphaF() * kCard2Opacity);
		q.setBrush(color2);
		card(kCard2Scale, kCard2Radius, kCard2Angle, 0.);

		q.setCompositionMode(QPainter::CompositionMode_Source);
		q.setBrush(Qt::transparent);
		card(kCard1Scale, kCard1Radius, kCard1Angle, gap);
		q.setCompositionMode(QPainter::CompositionMode_SourceOver);
		auto color1 = color;
		color1.setAlphaF(color.alphaF() * kCard1Opacity);
		q.setBrush(color1);
		card(kCard1Scale, kCard1Radius, kCard1Angle, 0.);

		q.setCompositionMode(QPainter::CompositionMode_Source);
		q.setBrush(Qt::transparent);
		q.drawRoundedRect(
			QRectF(peek - gap, -gap, size + 2 * gap, size + 2 * gap),
			rounding + gap,
			rounding + gap);
	}
	p.drawImage(QPointF(x - peek, y), cache.image);
}

bool PeerUserpicLoading(const PeerUserpicView &view) {
	return view.cloud && view.cloud->isNull();
}

void ValidateUserpicCache(
		PeerUserpicView &view,
		const QImage *cloud,
		const EmptyUserpic *empty,
		int size,
		PeerUserpicShape shape) {
	Expects(cloud != nullptr || empty != nullptr);

	const auto full = QSize(size, size);
	const auto version = style::PaletteVersion();
	const auto shapeValue = static_cast<uint32>(shape) & 3;
	const auto triState = TriangleGramUserpic::PackedState();
	const auto regenerate = (view.cached.size() != QSize(size, size))
		|| (view.shape != shapeValue)
		|| (view.triState != triState)
		|| (cloud && !view.empty.null())
		|| (empty && empty != view.empty.get())
		|| (empty && view.paletteVersion != version);
	if (!regenerate) {
		return;
	}
	view.empty = empty;
	view.shape = shapeValue;
	view.paletteVersion = version;
	view.triState = triState;

	const auto triOverride = TriangleGramUserpic::ShouldOverrideShape(shape);

	if (cloud) {
		view.cached = cloud->scaled(
			full,
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation);
		if (triOverride) {
			view.cached = Images::Round(
				std::move(view.cached),
				ImageRoundRadius::TriangleGramUserpic);
		} else if (shape == PeerUserpicShape::Monoforum) {
			view.cached = Ui::ApplyMonoforumShape(std::move(view.cached));
		} else if (shape == PeerUserpicShape::Forum) {
			view.cached = Images::Round(
				std::move(view.cached),
				Images::CornersMask(size
					* Ui::ForumUserpicRadiusMultiplier()
					/ style::DevicePixelRatio()));
		} else {
			view.cached = Images::Circle(std::move(view.cached));
		}
	} else {
		if (view.cached.size() != full) {
			view.cached = QImage(full, QImage::Format_ARGB32_Premultiplied);
		}
		view.cached.fill(Qt::transparent);

		auto p = QPainter(&view.cached);
		if (triOverride) {
			empty->paintCircle(p, 0, 0, size, size);
		} else if (shape == PeerUserpicShape::Monoforum) {
			empty->paintMonoforum(p, 0, 0, size, size);
		} else if (shape == PeerUserpicShape::Forum) {
			empty->paintRounded(
				p,
				0,
				0,
				size,
				size,
				size * Ui::ForumUserpicRadiusMultiplier());
		} else {
			empty->paintCircle(p, 0, 0, size, size);
		}
	}
}

}
