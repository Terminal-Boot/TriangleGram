#pragma once

namespace Data {
struct UniqueGift;
struct ResaleGiftsDescriptor;
}

namespace Info::PeerGifts {
struct GiftTypeStars;
}

namespace Main {
class Session;
class SessionShow;
}

namespace Window {
class SessionController;
}

namespace Ui {

class VerticalLayout;

void ShowResaleGiftBoughtToast(
	std::shared_ptr<Main::SessionShow> show,
	not_null<PeerData*> to,
	const Data::UniqueGift &gift);

[[nodiscard]] rpl::lifetime ShowStarGiftResale(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	uint64 giftId,
	QString title,
	Fn<void()> finishRequesting);

void AddResaleGiftsList(
	not_null<Window::SessionController*> window,
	not_null<PeerData*> peer,
	not_null<VerticalLayout*> container,
	Data::ResaleGiftsDescriptor descriptor,
	rpl::variable<bool> *starsOnly = nullptr,
	Fn<void(std::shared_ptr<Data::UniqueGift>)> bought = nullptr,
	bool forCraft = false,
	Fn<void(int)> countChanged = nullptr);

}
