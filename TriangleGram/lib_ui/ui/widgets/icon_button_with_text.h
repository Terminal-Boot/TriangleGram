#pragma once

#include "ui/widgets/buttons.h"

namespace Ui {

class IconButtonWithText final : public Ui::IconButton {
public:
	IconButtonWithText(
		not_null<RpWidget*> parent,
		const style::IconButtonWithText &st);

	void setText(const QString &text);

	QString accessibilityName() override {
		return _text;
	}

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	const style::IconButtonWithText &_st;
	QString _text;

};

}
