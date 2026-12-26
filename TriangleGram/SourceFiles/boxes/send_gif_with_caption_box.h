#pragma once

class PeerData;
class DocumentData;
enum class PremiumFeature;

namespace Api {
struct SendOptions;
}

namespace SendMenu {
struct Details;
}

namespace HistoryView {
class Element;
}

namespace Window {
class SessionController;
}

namespace ChatHelpers {
class Show;
}

namespace Ui {

struct PreparedList;

class GenericBox;
class InputField;

void SetupCaptionFieldInBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller,
	not_null<Ui::InputField*> field,
	PeerData *panelPeer,
	Fn<bool(not_null<DocumentData*>)> allowWithoutPremium,
	PremiumFeature premiumFeature);

void EditCaptionBox(
	not_null<Ui::GenericBox*> box,
	not_null<HistoryView::Element*> view);

void SendGifWithCaptionBox(
	not_null<Ui::GenericBox*> box,
	not_null<DocumentData*> document,
	not_null<PeerData*> peer,
	const SendMenu::Details &details,
	TextWithTags initialText,
	Fn<void(Api::SendOptions, TextWithTags, Ui::PreparedList&&)> done,
	Fn<void(TextWithTags)> cancelled);

void SendGifWithCaption(
	std::shared_ptr<ChatHelpers::Show> show,
	not_null<Ui::InputField*> field,
	not_null<DocumentData*> document,
	not_null<PeerData*> peer,
	const SendMenu::Details &details,
	Fn<void(Api::SendOptions, TextWithTags, Ui::PreparedList&&)> send);

}
