#pragma once

#include <QtCore/QRect>

namespace Ui {

[[nodiscard]] std::vector<QRect> LayoutMediaGroupGeometry(
	const std::vector<QSize> &sizes,
	int maxWidth,
	int minWidth,
	int spacing);

}
