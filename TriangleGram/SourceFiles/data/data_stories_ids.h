#pragma once

#include "data/data_abstract_sparse_ids.h"

class PeerData;

namespace Main {
class Session;
}

namespace Data {

using StoriesIdsSlice = AbstractSparseIds<std::vector<StoryId>>;

[[nodiscard]] rpl::producer<StoriesIdsSlice> AlbumStoriesIds(
	not_null<PeerData*> peer,
	int albumId,
	StoryId aroundId,
	int limit);

}
