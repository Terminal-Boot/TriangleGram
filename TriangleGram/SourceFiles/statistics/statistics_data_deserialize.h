#pragma once

namespace Data {
struct StatisticalChart;
}

class QByteArray;

namespace Statistic {

[[nodiscard]] Data::StatisticalChart StatisticalChartFromJSON(
	const QByteArray &json);

}
