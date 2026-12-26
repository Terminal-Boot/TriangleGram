#pragma once

class History;

namespace Support {

[[nodiscard]] int SendPreloadRequest(
	not_null<History*> history,
	Fn<void()> retry);

}
