#pragma once

struct RequestPeerQuery;

namespace Main {
class Session;
class SessionShow;
}

namespace Ui {
class BoxContent;
}

namespace Window {
class SessionNavigation;
}

void ShowChoosePeerBox(
	not_null<Window::SessionNavigation*> navigation,
	not_null<UserData*> bot,
	RequestPeerQuery query,
	Fn<void(std::vector<not_null<PeerData*>>)> chosen,
	Fn<void()> cancelled = nullptr);

void ShowChoosePeerBox(
	std::shared_ptr<Main::SessionShow> show,
	not_null<UserData*> bot,
	RequestPeerQuery query,
	Fn<void(std::vector<not_null<PeerData*>>)> chosen,
	Fn<void()> cancelled = nullptr);
