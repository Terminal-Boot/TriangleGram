#pragma once

namespace Main {
class Session;
}

namespace Window {
class SessionController;
}

namespace TriangleGram::ChannelFeed {

void Show(not_null<Window::SessionController*> controller);
void ShowSettings(not_null<Window::SessionController*> controller);
[[nodiscard]] int UnreadCount(not_null<Main::Session*> session);
[[nodiscard]] bool IsFeedList(const void *delegate);

}
