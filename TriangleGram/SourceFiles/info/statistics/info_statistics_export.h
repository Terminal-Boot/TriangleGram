#pragma once

class PeerData;

namespace Data {
struct AnyStatistics;
struct StatisticalGraph;
}

namespace Ui {
class RpWidget;
class Show;
}

namespace Info::Statistics {

[[nodiscard]] bool ExportAvailable(const Data::AnyStatistics &stats);

void ExportToFile(
	not_null<Ui::RpWidget*> parent,
	std::shared_ptr<Ui::Show> show,
	not_null<PeerData*> peer,
	const Data::AnyStatistics &stats,
	const Data::StatisticalGraph &pollVotes,
	FullMsgId contextId,
	FullStoryId storyId);

}
