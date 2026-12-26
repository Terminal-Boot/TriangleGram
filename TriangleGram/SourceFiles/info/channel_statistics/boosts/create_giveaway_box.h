#pragma once

class PeerData;

namespace Data {
struct BoostPrepaidGiveaway;
}

namespace Window {
class SessionNavigation;
}

namespace Ui {
class GenericBox;
}

void CreateGiveawayBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionNavigation*> navigation,
	not_null<PeerData*> peer,
	Fn<void()> reloadOnDone,
	std::optional<Data::BoostPrepaidGiveaway> prepaidGiveaway);
