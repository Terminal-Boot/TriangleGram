#pragma once

#include "base/basic_types.h"
#include "ui/style/style_core_types.h"

class QAction;

namespace Ui {
class PopupMenu;
}

namespace Menu {

not_null<QAction*> AddCheckedAction(
	not_null<Ui::PopupMenu*> menu,
	const QString &text,
	Fn<void()> callback,
	const style::icon *icon,
	bool checked);

not_null<QAction*> AddActiveColorAction(
	not_null<Ui::PopupMenu*> menu,
	const QString &text,
	Fn<void()> callback,
	const style::icon *icon,
	bool active,
	int premiumStarSize = 0);

}
