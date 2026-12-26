#pragma once

namespace Ui {
class RpWidget;
}

namespace Main {
class SessionShow;
}

namespace HistoryView {

void ShowTopPeersSelector(
	not_null<Ui::RpWidget*> parent,
	std::shared_ptr<Main::SessionShow> show,
	FullMsgId fullId,
	QPoint globalPos);

}
