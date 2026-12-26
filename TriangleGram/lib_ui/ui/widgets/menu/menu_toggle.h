#pragma once

#include "ui/widgets/menu/menu_action.h"
#include "styles/style_widgets.h"

namespace Ui {
class ToggleView;
}

namespace Ui::Menu {

class Toggle : public Action {
public:
	Toggle(
		not_null<Menu*> parent,
		const style::Menu &st,
		const QString &text,
		Fn<void()> &&callback,
		const style::icon *icon,
		const style::icon *iconOver);
	~Toggle();

	void finishAnimating() override;

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	const style::margins &_padding;
	const int _toggleShift;
	const style::Toggle &_itemToggle;
	const style::Toggle &_itemToggleOver;
	std::unique_ptr<ToggleView> _toggle;

};

}
