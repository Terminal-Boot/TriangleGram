#pragma once

#include "ui/rp_widget.h"
#include "ui/rect_part.h"

namespace style {
struct DividerBar;
}

namespace st {
extern const style::DividerBar &defaultDividerBar;
extern const int &boxDividerHeight;
}

namespace Ui {

class BoxContentDivider : public Ui::RpWidget {
public:
	BoxContentDivider(
		QWidget *parent,
		int height = st::boxDividerHeight,
		const style::DividerBar &st = st::defaultDividerBar,
		RectParts parts = RectPart::Top | RectPart::Bottom);

	[[nodiscard]] const style::color &color() const;

	QAccessible::Role accessibilityRole() override {
		return QAccessible::Role::Separator;
	}

protected:
	void paintEvent(QPaintEvent *e) override;

	void paintTop(QPainter &p, int skip = 0);
	void paintBottom(QPainter &p, int skip = 0);

private:
	const style::DividerBar &_st;
	const RectParts _parts;

};

}
