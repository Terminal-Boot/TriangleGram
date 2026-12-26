#pragma once

#include "ui/style/style_core.h"

namespace anim {
enum class type : uchar;
}

namespace base {
template <typename T>
class unique_qptr;
}

namespace style {
struct PopupMenu;
struct MenuSeparator;
}

namespace Ui {
class RpWidget;
class PopupMenu;
}

namespace Ui::Menu {

class ItemBase;

struct MenuCallback final {
public:
	struct Args {
		QString text;
		Fn<void()> handler;
		const style::icon *icon;
		const style::MenuSeparator *separatorSt = nullptr;
		FnMut<void(not_null<Ui::PopupMenu*>)> fillSubmenu;
		FnMut<base::unique_qptr<ItemBase>(not_null<PopupMenu*>)> make;
		const style::PopupMenu *submenuSt = nullptr;
		rpl::producer<anim::type> hideRequests;
		int addTopShift = 0;
		bool isSeparator = false;
		bool isAttention = false;
	};
	using Callback = Fn<QAction*(Args&&)>;

	explicit MenuCallback(Callback callback);

	QAction *operator()(Args &&args) const;
	QAction *operator()(
		const QString &text,
		Fn<void()> handler,
		const style::icon *icon) const;
private:
	Callback _callback;
};

}
