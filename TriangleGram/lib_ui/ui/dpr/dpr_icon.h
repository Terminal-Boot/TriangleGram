#pragma once

#include "ui/style/style_core.h"

class QImage;

namespace dpr {

[[nodiscard]] QImage IconFrame(
	const style::icon &icon,
	const QColor &color,
	double ratio);

}
