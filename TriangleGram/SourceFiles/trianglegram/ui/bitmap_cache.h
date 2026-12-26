#pragma once

#include <QtCore/QCache>
#include <QtCore/QMutex>
#include <QtCore/QPair>
#include <QtGui/QImage>
#include <algorithm>
#include <utility>

namespace TriangleGram {

class BitmapCache final {
public:
	[[nodiscard]] QImage get(qint64 id) const {
		QMutexLocker lock(&_mutex);
		const auto image = _originals.object(id);
		return image ? *image : QImage();
	}

	void put(qint64 id, QImage image) {
		if (!image.isNull()) {
			QMutexLocker lock(&_mutex);
			_originals.insert(id, new QImage(std::move(image)));
		}
	}

	void copy(qint64 from, qint64 to) {
		QMutexLocker lock(&_mutex);
		if (const auto image = _originals.object(from); image && from != to) {
			_originals.insert(to, new QImage(*image));
		}
	}

	void remove(qint64 id) {
		QMutexLocker lock(&_mutex);
		_originals.remove(id);
		if (_originals.isEmpty()) {
			_tints.clear();
		}
	}

	void clearTints() {
		QMutexLocker lock(&_mutex);
		_tints.clear();
	}

	template <typename Filter>
	[[nodiscard]] QImage tinted(
			const QImage &source,
			quint32 mul,
			quint32 add,
			Filter filter) {
		if (source.isNull() || (mul == 0xFFFFFFU && !add)) {
			return source;
		}
		const auto key = qMakePair(source.cacheKey(), (quint64(mul) << 32) | add);
		{
			QMutexLocker lock(&_mutex);
			if (const auto cached = _tints.object(key)) {
				return *cached;
			}
		}
		auto image = filter(source, mul, add);
		const auto bytes = image.sizeInBytes();
		if (bytes > 0 && bytes <= kTintBytes) {
			const auto cost = std::max(int(bytes), kTintBytes / kTintCount);
			QMutexLocker lock(&_mutex);
			_tints.insert(key, new QImage(image), cost);
		}
		return image;
	}

private:
	static constexpr auto kTintBytes = 16 * 1024 * 1024;
	static constexpr auto kTintCount = 256;
	mutable QMutex _mutex;
	QCache<qint64, QImage> _originals{ 1024 };
	QCache<QPair<qint64, quint64>, QImage> _tints{ kTintBytes };
};

}
