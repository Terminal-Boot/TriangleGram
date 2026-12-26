#pragma once

namespace Data {
struct StoryAlbum;
}

namespace Ui {
class GenericBox;
}

namespace Window {
class SessionNavigation;
}

namespace Info::Stories {

void NewAlbumBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionNavigation*> navigation,
	not_null<PeerData*> peer,
	StoryId addId,
	Fn<void(Data::StoryAlbum)> added);

void EditAlbumNameBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionNavigation*> navigation,
	not_null<PeerData*> peer,
	int id,
	QString current,
	Fn<void(QString)> done);

}
