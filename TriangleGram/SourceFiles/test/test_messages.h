#pragma once

#include "base/basic_types.h"

struct MsgId;
class History;
class HistoryItem;

namespace rpl {
class lifetime;
}

namespace Test {

class SentMessageWatcher final {
public:
	using Predicate = Fn<bool(not_null<HistoryItem*>)>;

	SentMessageWatcher(
		not_null<History*> history,
		MsgId highWater,
		Predicate predicate,
		QString diagnosticTag,
		rpl::lifetime &lifetime);

	[[nodiscard]] HistoryItem *poll();

private:
	struct State;
	const std::shared_ptr<State> _state;

};

}
