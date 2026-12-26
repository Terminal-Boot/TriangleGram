#pragma once

namespace Ui {
enum class TouchScrollState;
}

namespace HistoryView {

void UpdateTouchSpeed(
	QPoint &speed,
	crl::time &speedTime,
	QPoint &prevPos,
	bool &prevPosValid,
	QPoint pos,
	Ui::TouchScrollState state);

}
