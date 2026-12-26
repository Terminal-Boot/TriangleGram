#pragma once

namespace ChatHelpers {
class Show;
}

namespace Data {
struct UniqueGift;
}

namespace Main {
class SessionShow;
}

namespace Ui {
class VerticalLayout;
}

namespace Wallet {

struct CollectibleTransfer;

[[nodiscard]] bool AddMoveToMyGiftsRow(
	not_null<Ui::VerticalLayout*> container,
	std::shared_ptr<Main::SessionShow> show,
	std::shared_ptr<const CollectibleTransfer> collectible,
	rpl::producer<bool> hidden);

void ShowAddressHeldGiftTransfer(
	std::shared_ptr<ChatHelpers::Show> show,
	std::shared_ptr<Data::UniqueGift> unique,
	Fn<void()> locked);

}
