#pragma once

class WindowListDelegate;

namespace HistoryView {
class ListWidget;
}

namespace Ui {
class ElasticScroll;
class RpWidget;
}

namespace Window {

class SectionWidget;

void SetupSwipeBackSection(
	not_null<Ui::RpWidget*> parent,
	not_null<Ui::ElasticScroll*> scroll,
	not_null<HistoryView::ListWidget*> list);

}
