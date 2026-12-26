// Copyright @Radolyn, 2026
#pragma once

#include "ui/rp_widget.h"
#include "ui/effects/animations.h"
#include <optional>

class ImageView : public Ui::RpWidget
{
public:
	ImageView(QWidget *parent);

	void setImage(const QImage &image);
	QImage getImage() const;

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;

private:
	void applyImage(QImage next);
	void clearTransition();
	void computeDiffImages(const QImage &prev, const QImage &curr);

	std::optional<QImage> pendingImage;
	QImage image;
	QImage prevImage;
	QImage baseImage;
	QImage prevDiffImage;
	QImage newDiffImage;

	Ui::Animations::Simple animation;

};
