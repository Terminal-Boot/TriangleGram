#pragma once

#include "ui/rp_widget.h"
#include "ui/effects/animations.h"

class IconPicker : public Ui::RpWidget
{
public:
	IconPicker(QWidget *parent);
	~IconPicker() = default;

	static constexpr int kColumns = 4;

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	[[nodiscard]] QRect cellRect(int row, int col) const;
	[[nodiscard]] int indexAt(QPoint pos) const;

	Ui::Animations::Simple _animation;
	QString _wasSelected;
	int _hovered = -1;
	std::unordered_map<QString, QImage> _cachedIcons;
};
