#pragma once

#include "styles/style_widgets.h"

class Painter;

namespace Ui {

class CrossAnimation {
public:
	static void paint(
		QPainter &p,
		const style::CrossAnimation &st,
		style::color color,
		int x,
		int y,
		int outerWidth,
		float64 shown,
		float64 loading = 0.);
	static void paintStaticLoading(
		QPainter &p,
		const style::CrossAnimation &st,
		style::color color,
		int x,
		int y,
		int outerWidth,
		float64 shown);

};

}
