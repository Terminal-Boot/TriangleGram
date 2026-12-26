#pragma once

namespace Data {
class SavedStarGiftId;
}

namespace Ui {
class GenericBox;
}

namespace Window {
class SessionNavigation;
}

namespace Info::PeerGifts {

void NewCollectionBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionNavigation*> navigation,
	not_null<PeerData*> peer,
	Data::SavedStarGiftId addId,
	Fn<void(MTPStarGiftCollection)> added);

void EditCollectionNameBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionNavigation*> navigation,
	not_null<PeerData*> peer,
	int id,
	QString current,
	Fn<void(QString)> done);

}
