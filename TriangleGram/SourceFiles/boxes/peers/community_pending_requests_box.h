#pragma once

class ChannelData;

namespace Window {
class SessionNavigation;
}

void ShowCommunityPendingRequestsBox(
	not_null<Window::SessionNavigation*> navigation,
	not_null<ChannelData*> community);
