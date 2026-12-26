#pragma once

namespace Data {
struct StatisticalChart;
}

namespace Statistic {

struct Limits;
class LinesFilterController;

struct PiePartData final {
	struct Part final {
		float64 roundedPercentage = 0;
		float64 stackedAngle = 0.;
		QString percentageText;
	};
	std::vector<Part> parts;
	bool pieHasSinglePart = false;
};

[[nodiscard]] PiePartData PiePartsPercentage(
	const std::vector<float64> &sums,
	float64 totalSum,
	bool round);

[[nodiscard]] PiePartData PiePartsPercentageByIndices(
	const Data::StatisticalChart &chartData,
	const std::shared_ptr<LinesFilterController> &linesFilter,
	const Limits &xIndices);

}
