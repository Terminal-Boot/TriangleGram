#pragma once

namespace Data {
struct StatisticalGraph;
}

namespace Api {

[[nodiscard]] Data::StatisticalGraph StatisticalGraphFromTL(
	const MTPStatsGraph &tl);

}
