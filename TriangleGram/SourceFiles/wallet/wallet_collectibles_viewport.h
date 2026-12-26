#pragma once

#include "ui/wrap/slide_wrap.h"
#include "ui/rp_widget.h"

namespace Ui {
class VerticalLayout;
}

namespace Wallet {

class CollectiblesViewport final : public Ui::RpWidget {
public:
	CollectiblesViewport(
		QWidget *parent,
		not_null<Ui::RpWidget*> above,
		not_null<Ui::SlideWrap<>*> skip);

	[[nodiscard]] not_null<Ui::VerticalLayout*> page() const;

protected:
	int resizeGetHeight(int newWidth) override;
	void visibleTopBottomUpdated(
		int visibleTop,
		int visibleBottom) override;

private:
	void placePage();

	const not_null<Ui::RpWidget*> _above;
	const not_null<Ui::SlideWrap<>*> _skip;
	const not_null<Ui::VerticalLayout*> _page;

};

}
