#pragma once

namespace Ui {
class GenericBox;
class Show;
}

namespace HistoryView {
enum class BadgeRole : uchar;
}

class PeerData;

void TagInfoBox(
	not_null<Ui::GenericBox*> box,
	std::shared_ptr<Ui::Show> show,
	not_null<PeerData*> peer,
	not_null<PeerData*> author,
	const QString &tagText,
	HistoryView::BadgeRole role);
