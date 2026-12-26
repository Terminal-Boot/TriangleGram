#include "ui/widgets/menu/menu_add_action_callback.h"

#include "ui/style/style_core.h"

namespace Ui::Menu {

MenuCallback::MenuCallback(MenuCallback::Callback callback)
: _callback(std::move(callback)) {
}

QAction *MenuCallback::operator()(Args &&args) const {
	return _callback(std::move(args));
}

QAction *MenuCallback::operator()(
		const QString &text,
		Fn<void()> handler,
		const style::icon *icon) const {
	return _callback({ text, std::move(handler), icon, nullptr });
}

}
