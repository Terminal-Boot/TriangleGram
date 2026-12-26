#pragma once

namespace Media::Encode {

struct CanvasBackground {
	QColor top;
	QColor bottom;

	[[nodiscard]] bool valid() const {
		return top.isValid() && bottom.isValid();
	}
};

[[nodiscard]] CanvasBackground DominantCanvasBackground(const QImage &image);

void PaintCanvasBackground(
	QPainter &p,
	const QRect &rect,
	const CanvasBackground &background);

}
