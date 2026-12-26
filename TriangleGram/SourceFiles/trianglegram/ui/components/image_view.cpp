// Copyright @Radolyn, 2026
#include "trianglegram/ui/components/image_view.h"

#include "trianglegram/features/message_shot/message_shot.h"
#include "trianglegram/utils/telegram_helpers.h"
#include "styles/style_trianglegram_styles.h"
#include "styles/style_chat.h"
#include "ui/painter.h"
#include <QtCore/QTimer>

ImageView::ImageView(QWidget *parent)
	: RpWidget(parent) {
}

void ImageView::setImage(const QImage &next) {
	if (image.isNull()) {
		applyImage(next);
	} else if (pendingImage) {
		pendingImage = next;
	} else if (image.cacheKey() != next.cacheKey()) {
		pendingImage = next;
		QTimer::singleShot(100, this, [this] {
			auto next = std::move(*pendingImage);
			pendingImage.reset();
			applyImage(std::move(next));
		});
	}
}

void ImageView::clearTransition() {
	prevImage = QImage();
	baseImage = QImage();
	prevDiffImage = QImage();
	newDiffImage = QImage();
}

void ImageView::applyImage(QImage next) {
	if (image == next) {
		return;
	}
	animation.stop();
	clearTransition();
	prevImage = std::move(image);
	image = std::move(next);
	const auto size = image.size() / style::DevicePixelRatio();
	setMinimumSize(size.grownBy(st::imageViewInnerPadding));
	if (prevImage.isNull() || anim::Disabled()) {
		prevImage = QImage();
		update();
		return;
	}
	if (!image.isNull() && prevImage.size() == image.size()) {
		computeDiffImages(prevImage, image);
		if (!baseImage.isNull()) {
			prevImage = QImage();
		}
	}
	animation.start([this] { update(); }, 0., 1., 300, anim::easeInCubic);
	animation.setFinishedCallback([this] {
		clearTransition();
		update();
	});
}

void ImageView::computeDiffImages(const QImage &prev, const QImage &curr) {
	const auto prevConverted = prev.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	const auto currConverted = curr.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	const auto w = prevConverted.width();
	const auto h = prevConverted.height();

	if (prevConverted.isNull() || currConverted.isNull()) {
		return;
	}
	constexpr auto format = QImage::Format_ARGB32_Premultiplied;
	auto base = QImage(w, h, format);
	auto prevDiff = QImage(w, h, format);
	auto newDiff = QImage(w, h, format);
	if (base.isNull() || prevDiff.isNull() || newDiff.isNull()) {
		return;
	}
	base.setDevicePixelRatio(currConverted.devicePixelRatio());
	prevDiff.setDevicePixelRatio(prevConverted.devicePixelRatio());
	newDiff.setDevicePixelRatio(currConverted.devicePixelRatio());

	for (auto y = 0; y < h; ++y) {
		const auto *prevLine = reinterpret_cast<const QRgb *>(prevConverted.constScanLine(y));
		const auto *currLine = reinterpret_cast<const QRgb *>(currConverted.constScanLine(y));
		auto *baseLine = reinterpret_cast<QRgb *>(base.scanLine(y));
		auto *prevDiffLine = reinterpret_cast<QRgb *>(prevDiff.scanLine(y));
		auto *newDiffLine = reinterpret_cast<QRgb *>(newDiff.scanLine(y));

		for (auto x = 0; x < w; ++x) {
			const auto same = (prevLine[x] == currLine[x]);
			baseLine[x] = same ? currLine[x] : 0;
			prevDiffLine[x] = same ? 0 : prevLine[x];
			newDiffLine[x] = same ? 0 : currLine[x];
		}
	}

	baseImage = std::move(base);
	prevDiffImage = std::move(prevDiff);
	newDiffImage = std::move(newDiff);
}

QImage ImageView::getImage() const {
	return pendingImage ? *pendingImage : image;
}

void ImageView::paintEvent(QPaintEvent *e) {
	Painter p(this);

	const auto brush = QBrush(TriangleGramFeatures::MessageShot::makeDefaultBackgroundColor());

	QPainterPath path;
	path.addRoundedRect(rect(), st::roundRadiusLarge, st::roundRadiusLarge);

	p.fillPath(path, brush);

	if (!baseImage.isNull()) {
		const auto realRect = rect().marginsRemoved(st::imageViewInnerPadding);

		const auto resizedRect = QRect(
			(realRect.width() - image.width() / style::DevicePixelRatio()) / 2 + st::imageViewInnerPadding.left(),
			(realRect.height() - image.height() / style::DevicePixelRatio()) / 2 + st::imageViewInnerPadding.top(),
			image.width() / style::DevicePixelRatio(),
			image.height() / style::DevicePixelRatio());

		p.drawImage(resizedRect, baseImage);

		const auto t = animation.value(1.0);

		if (t < 1.0) {
			p.setOpacity(1.0 - t);
			p.drawImage(resizedRect, prevDiffImage);
			p.setOpacity(1.0);
		}

		if (t > 0.0) {
			p.setOpacity(t);
			p.drawImage(resizedRect, newDiffImage);
			p.setOpacity(1.0);
		}
	} else {
		if (!prevImage.isNull()) {
			const auto realRect = rect().marginsRemoved(st::imageViewInnerPadding);

			const auto resizedRect = QRect(
				(realRect.width() - prevImage.width() / style::DevicePixelRatio()) / 2 + st::imageViewInnerPadding.left(),
				(realRect.height() - prevImage.height() / style::DevicePixelRatio()) / 2 + st::imageViewInnerPadding.top(),
				prevImage.width() / style::DevicePixelRatio(),
				prevImage.height() / style::DevicePixelRatio());

			const auto opacity = 1.0 - animation.value(1.0);
			p.setOpacity(opacity);
			p.drawImage(resizedRect, prevImage);
			p.setOpacity(1.0);
		}

		if (!image.isNull()) {
			const auto realRect = rect().marginsRemoved(st::imageViewInnerPadding);

			const auto resizedRect = QRect(
				(realRect.width() - image.width() / style::DevicePixelRatio()) / 2 + st::imageViewInnerPadding.left(),
				(realRect.height() - image.height() / style::DevicePixelRatio()) / 2 + st::imageViewInnerPadding.top(),
				image.width() / style::DevicePixelRatio(),
				image.height() / style::DevicePixelRatio());

			const auto opacity = animation.value(1.0);
			p.setOpacity(opacity);
			p.drawImage(resizedRect, image);
			p.setOpacity(1.0);
		}
	}
}

void ImageView::mousePressEvent(QMouseEvent *e) {
}
