#include "ui/gl/gl_math.h"

namespace Ui::GL {

QVector4D Uniform(const QRect &rect, float factor) {
	return QVector4D(
		rect.x() * factor,
		rect.y() * factor,
		rect.width() * factor,
		rect.height() * factor);
}

QVector4D Uniform(const Rect &rect) {
	return QVector4D(rect.x(), rect.y(), rect.width(), rect.height());
}

QSizeF Uniform(QSize size) {
	return size;
}

Rect TransformRect(const Rect &raster, QSize viewport, float factor) {
	return {
		raster.left() * factor,
		float(viewport.height() - raster.bottom()) * factor,
		raster.width() * factor,
		raster.height() * factor,
	};
}

}
