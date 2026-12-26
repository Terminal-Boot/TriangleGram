#pragma once

class DocumentData;
class HistoryItem;

namespace Ui {
class PopupMenu;
}

namespace Ui::Menu {
struct MenuCallback;
}

namespace Window {
class SessionController;
}

namespace HistoryView {

class ListWidget;

void AddSaveDocumentAction(
	const Ui::Menu::MenuCallback &addAction,
	not_null<HistoryItem*> item,
	not_null<DocumentData*> document,
	not_null<Window::SessionController*> controller);

void AddSaveDocumentAction(
	not_null<Ui::PopupMenu*> menu,
	HistoryItem *item,
	not_null<DocumentData*> document,
	not_null<ListWidget*> list);

}
