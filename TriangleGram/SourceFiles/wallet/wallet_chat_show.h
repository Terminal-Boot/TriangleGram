#pragma once

namespace ChatHelpers {
class Show;
}

namespace Main {
class SessionShow;
}

namespace Wallet {

[[nodiscard]] std::shared_ptr<ChatHelpers::Show> MakeChatShow(
	std::shared_ptr<Main::SessionShow> show,
	bool resolveWindows);

}
