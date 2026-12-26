#pragma once

namespace Data {
enum class StorySourcesList : uchar;
class Story;
}

namespace Main {
class Session;
}

namespace Window {
class SessionController;
}

namespace Dialogs::Stories {

struct Content;
struct ShowMenuRequest;

[[nodiscard]] rpl::producer<Content> ContentForSession(
	not_null<Main::Session*> session,
	Data::StorySourcesList list);

[[nodiscard]] rpl::producer<Content> LastForPeer(not_null<PeerData*> peer);

void FillSourceMenu(
	not_null<Window::SessionController*> controller,
	const ShowMenuRequest &request);

}
