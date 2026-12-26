#pragma once

#include <QtCore/QRect>

namespace rect {

namespace m {
namespace sum {

[[nodiscard]] inline int h(const QMargins &margins) {
	return margins.left() + margins.right();
}

[[nodiscard]] inline float64 h(const QMarginsF &margins) {
	return margins.left() + margins.right();
}

[[nodiscard]] inline int v(const QMargins &margins) {
	return margins.top() + margins.bottom();
}

[[nodiscard]] inline float64 v(const QMarginsF &margins) {
	return margins.top() + margins.bottom();
}

}

namespace pos {

[[nodiscard]] inline QPoint tl(const QMargins &margins) {
	return { margins.left(), margins.top() };
}

[[nodiscard]] inline QPointF tl(const QMarginsF &margins) {
	return { margins.left(), margins.top() };
}

}
}

[[nodiscard]] inline int right(const QRect &r) {
	return r.left() + r.width();
}

[[nodiscard]] inline float64 right(const QRectF &r) {
	return r.left() + r.width();
}

[[nodiscard]] inline int right(not_null<QWidget*> w) {
	return w->x() + w->width();
}

[[nodiscard]] inline int bottom(const QRect &r) {
	return r.top() + r.height();
}

[[nodiscard]] inline float64 bottom(const QRectF &r) {
	return r.top() + r.height();
}

[[nodiscard]] inline int bottom(not_null<const QWidget*> w) {
	return w->y() + w->height();
}

[[nodiscard]] inline QPoint center(const QRect &r) {
	return { r.left() + r.width() / 2, r.top() + r.height() / 2 };
}

[[nodiscard]] inline QPointF center(const QRectF &r) {
	return { r.left() + r.width() / 2, r.top() + r.height() / 2 };
}

[[nodiscard]] inline QPoint center(not_null<const QWidget*> w) {
	return { w->x() + w->width() / 2, w->y() + w->height() / 2 };
}

}

[[nodiscard]] inline QRect Rect(const QSize &s) {
	return QRect(QPoint(), s);
}

[[nodiscard]] inline QRectF Rect(const QSizeF &s) {
	return QRectF(QPointF(), s);
}

[[nodiscard]] inline QRect Rect(int x, int y, const QSize &s) {
	return QRect(QPoint(x, y), s);
}

[[nodiscard]] inline QRectF Rect(float64 x, float64 y, const QSizeF &s) {
	return QRectF(QPointF(x, y), s);
}

[[nodiscard]] inline QSize Size(int side) {
	return QSize(side, side);
}

[[nodiscard]] inline QSizeF Size(float64 side) {
	return QSizeF(side, side);
}

[[nodiscard]] inline QMargins Margins(int side) {
	return QMargins{ side, side, side, side };
}

[[nodiscard]] inline QMarginsF Margins(float64 side) {
	return QMarginsF{ side, side, side, side };
}
