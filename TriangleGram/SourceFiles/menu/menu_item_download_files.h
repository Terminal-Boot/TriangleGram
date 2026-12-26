#pragma once

class HistoryInner;
class HistoryItem;

namespace Ui {
class PopupMenu;
}

namespace HistoryView {
class ListWidget;
struct SelectedItem;
}

namespace Window {
class SessionController;
}

namespace Menu {

void AddDownloadFilesAction(
	not_null<Ui::PopupMenu*> menu,
	not_null<Window::SessionController*> window,
	const std::vector<HistoryView::SelectedItem> &selectedItems,
	not_null<HistoryView::ListWidget*> list);

void AddDownloadFilesAction(
	not_null<Ui::PopupMenu*> menu,
	not_null<Window::SessionController*> window,
	const std::vector<not_null<HistoryItem*>> &items,
	not_null<HistoryInner*> list);

}
