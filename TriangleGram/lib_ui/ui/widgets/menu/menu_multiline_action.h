#pragma once

#include "ui/widgets/menu/menu_item_base.h"

namespace style {
struct FlatLabel;
struct Menu;
}

namespace Ui {
class FlatLabel;
class RpWidget;
}

namespace Ui::Text {
struct MarkedContext;
}

namespace Ui::Menu {

class MultilineAction final : public ItemBase {
public:
	MultilineAction(
		not_null<Menu*> parent,
		const style::Menu &st,
		const style::FlatLabel &stLabel,
		QPoint labelPosition,
		TextWithEntities &&about,
		const style::icon *icon = nullptr,
		const style::icon *iconOver = nullptr);
	MultilineAction(
		not_null<Menu*> parent,
		const style::Menu &st,
		const style::FlatLabel &stLabel,
		QPoint labelPosition,
		TextWithEntities &&about,
		const Text::MarkedContext &context,
		const style::icon *icon = nullptr,
		const style::icon *iconOver = nullptr);

	not_null<QAction*> action() const override;
	bool isEnabled() const override;

private:
	int contentHeight() const override;
	QImage prepareRippleMask() const override;
	void paintEvent(QPaintEvent *e) override;
	void updateMinWidth();

	const style::Menu &_st;
	const style::icon *_icon;
	const style::icon *_iconOver;
	const QPoint _labelPosition;
	const base::unique_qptr<Ui::FlatLabel> _text;
	const not_null<QAction*> _dummyAction;

};

}
