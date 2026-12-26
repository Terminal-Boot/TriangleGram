#pragma once

#include "ui/widgets/menu/menu_action.h"

namespace Ui {
class DynamicImage;
}

namespace Menu {

class ActionWithThumbnail final : public Ui::Menu::Action {
public:
	ActionWithThumbnail(
		not_null<Ui::Menu::Menu*> parent,
		const style::Menu &st,
		not_null<QAction*> action,
		std::shared_ptr<Ui::DynamicImage> thumbnail,
		int thumbnailSize);
	~ActionWithThumbnail();

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	std::shared_ptr<Ui::DynamicImage> _thumbnail;
	int _thumbnailSize = 0;

};

}
