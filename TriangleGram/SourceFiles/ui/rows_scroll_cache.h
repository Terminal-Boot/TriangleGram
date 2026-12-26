#pragma once

#include "base/timer.h"
#include <QtCore/QCache>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <algorithm>

namespace Ui {

class RowsScrollCache final {
public:
	explicit RowsScrollCache(Fn<void()> stopped);

	void markScrolling();
	[[nodiscard]] bool scrolling() const {
		return _scrolling;
	}
	[[nodiscard]] bool paintCached(
			QPainter &p,
			uint64 rowId,
			QSize physicalSize,
			int ratio) const {
		const auto image = _images.object(rowId);
		if (!image || image->size() != physicalSize
			|| image->devicePixelRatio() != ratio) {
			return false;
		}
		p.drawImage(0, 0, *image);
		return true;
	}

	template <typename PaintToImage>
	void paintRow(
			QPainter &p,
			uint64 rowId,
			QSize physicalSize,
			int ratio,
			PaintToImage &&paintToImage) {
		if (paintCached(p, rowId, physicalSize, ratio)) {
			return;
		}
		_images.remove(rowId);
		auto image = QImage(physicalSize, QImage::Format_RGB32);
		image.setDevicePixelRatio(ratio);
		paintToImage(image);
		p.drawImage(0, 0, image);
		const auto bytes = image.sizeInBytes();
		if (bytes > 0 && bytes <= kMemoryLimit) {
			const auto cost = std::max(int(bytes), kMemoryLimit / kLimit);
			_images.insert(rowId, new QImage(std::move(image)), cost);
		}
	}

	void invalidate(uint64 rowId);
	void clear();

private:
	static constexpr auto kLimit = 256;
	static constexpr auto kMemoryLimit = 24 * 1024 * 1024;

	QCache<quint64, QImage> _images{ kMemoryLimit };
	base::Timer _stopTimer;
	bool _scrolling = false;

};

}
