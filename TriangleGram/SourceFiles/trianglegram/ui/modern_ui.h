#pragma once

#include <QtCore/QRect>
#include <QtGui/QColor>
#include <vector>

class Painter;
class QPainter;
class QWidget;

namespace Window {
class SessionController;
}

namespace TriangleGram::ModernUi {

using BackdropPainter = Fn<void(Painter&, QRect)>;

void PaintFrostedTopBar(
	QPainter &p,
	not_null<Window::SessionController*> controller,
	not_null<QWidget*> widget,
	QRect localRect,
	const BackdropPainter &paintBackdrop = {},
	const std::vector<QRect> &pills = {});

void PaintFloatingComposeSurface(
	QPainter &p,
	not_null<Window::SessionController*> controller,
	not_null<QWidget*> widget,
	QRect localRect,
	int radius,
	QColor baseColor,
	const BackdropPainter &paintBackdrop = {});

[[nodiscard]] std::vector<std::pair<QRect, int>> ComposePills(
	QRect bar,
	int margin,
	QRect field,
	int sendWidth,
	int buttonHeight);

void PaintFloatingComposePills(
	QPainter &p,
	not_null<Window::SessionController*> controller,
	not_null<QWidget*> widget,
	QRect backdropRect,
	const std::vector<std::pair<QRect, int>> &pills,
	QColor baseColor,
	const BackdropPainter &paintBackdrop = {});

void PaintFrostedBottomBar(
	QPainter &p,
	not_null<Window::SessionController*> controller,
	not_null<QWidget*> widget,
	QRect localRect,
	QColor baseColor,
	const BackdropPainter &paintBackdrop = {});

void PaintFrostedMiniPlayer(
	QPainter &p,
	QRect localRect,
	QColor baseColor);

void PaintFloatingCard(
	QPainter &p,
	QRect localRect,
	int radius,
	QColor bgColor);

void PaintGlassChrome(
	QPainter &p,
	QRect localRect,
	int radius,
	QColor baseColor,
	QColor accentRim = {});

void PaintGlassPill(
	QPainter &p,
	QRect localRect,
	int radius,
	QColor bgColor,
	bool elevated = true,
	QColor accentRim = {});

void PaintGlassDialogRow(
	QPainter &p,
	QRect pill,
	int radius,
	QColor bgColor,
	bool active,
	bool selected);

}
