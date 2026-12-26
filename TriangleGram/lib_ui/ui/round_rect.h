#pragma once

#include "ui/rect_part.h"
#include "ui/style/style_core.h"

enum class ImageRoundRadius;
class QPainter;

namespace Ui {

[[nodiscard]] QPainterPath ComplexRoundedRectPath(
	const QRect &rect,
	int topLeftRadius,
	int topRightRadius,
	int bottomLeftRadius,
	int bottomRightRadius);

void DrawRoundedRect(
	QPainter &p,
	const QRect &rect,
	const QBrush &brush,
	const std::array<QImage, 4> &corners,
	RectParts parts = RectPart::Full);

class RoundRect final {
public:
	RoundRect(ImageRoundRadius radius, const style::color &color);
	RoundRect(int radius, const style::color &color);

	[[nodiscard]] const style::color &color() const;
	void setColor(const style::color &color);
	void paint(
		QPainter &p,
		const QRect &rect,
		RectParts parts = RectPart::Full) const;
	void paintSomeRounded(
		QPainter &p,
		const QRect &rect,
		RectParts corners) const;

private:
	void validate() const;

	style::color _color;
	mutable std::array<QImage, 4> _corners;
	mutable QColor _cornersColor;
	Fn<void()> _refresh;

	rpl::lifetime _lifetime;

};

}
