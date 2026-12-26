#pragma once

namespace Ui {
class GenericBox;
}

void PinMessageBox(
	not_null<Ui::GenericBox*> box,
	not_null<HistoryItem*> item);
