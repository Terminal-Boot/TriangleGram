#pragma once

namespace Ui {

[[nodiscard]] std::vector<int> LayoutSliderTickLabels(
	const std::vector<int> &centers,
	const std::vector<int> &widths,
	int outer,
	int minGap);

}
