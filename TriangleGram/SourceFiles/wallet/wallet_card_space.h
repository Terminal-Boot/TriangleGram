#pragma once

#include <QtGui/QPolygonF>
#include <QtGui/QTransform>

namespace Data {
struct StoryArea;
}

namespace Wallet {

struct CardFold {
	QRect rest;
	QPolygonF quad;
	QTransform transform;
	float64 topY = 0.;
	float64 bottomY = 0.;
	float64 opacity = 1.;
	float64 fold = 0.;
	bool valid = false;
};

struct CardTextLayout {
	style::font addressFont;
	int addressBaseline = 0;
	int stripLeft = 0;
	int nameLeft = 0;
	int nameTop = 0;
	int nameMax = 0;
};

[[nodiscard]] QRect CardQrRect(int cardWidth);
[[nodiscard]] CardTextLayout ComputeCardTextLayout(
	QSize card,
	const style::font &nameFont);

[[nodiscard]] CardFold ComputeCardFold(QRect cardRest, float64 fold);
[[nodiscard]] QPolygonF CardFoldOutline(const CardFold &fold);
[[nodiscard]] QPointF CardFoldPoint(const CardFold &fold, QPointF local);
[[nodiscard]] QPointF CardFoldLimitPoint(const CardFold &fold, QPointF local);
[[nodiscard]] std::optional<QPointF> CardFoldLocal(
	const CardFold &fold,
	QPointF point);
[[nodiscard]] float64 CardFoldScale(const CardFold &fold, QPointF local);

[[nodiscard]] QPointF CardStickerCenter(
	const Data::StoryArea &area,
	QSize card);
[[nodiscard]] float64 CardStickerRotation(const Data::StoryArea &area);
[[nodiscard]] int CardStickerSide(const Data::StoryArea &area, QSize card);
[[nodiscard]] int CardStickerOutline(int frameSide);
[[nodiscard]] float64 CardStickerOuterSide(int side, int ratio);
[[nodiscard]] float64 CardStickerMinimumSide(float64 side, QSize card);
[[nodiscard]] float64 CardStickerPreferredSide(QSize card);
[[nodiscard]] std::optional<QPointF> CardStickerClampedCenter(
	QPointF center,
	QSize card);
[[nodiscard]] bool CardStickerContains(
	const Data::StoryArea &area,
	QSize card,
	int ratio,
	QPointF local);
[[nodiscard]] Data::StoryArea CardStickerArea(
	QPointF center,
	float64 side,
	float64 rotation,
	QSize card);
[[nodiscard]] std::optional<Data::StoryArea> CardStickerAutoArea(
	const std::vector<Data::StoryArea> &shown,
	QSize card,
	int ratio);

}
