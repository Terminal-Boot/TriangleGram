#pragma once

#ifdef Q_OS_MAC

#include <QtCore/QSize>

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0) && !defined DESKTOP_APP_DISABLE_PRIVATE_QT_API

class QRhi;
class QRhiTexture;

namespace Media::View {

class MetalTextureCache final {
public:
	MetalTextureCache();
	~MetalTextureCache();

	bool createTexturesFromPixelBuffer(
		QRhi *rhi,
		void *cvPixelBuffer,
		QRhiTexture **yTexture,
		QRhiTexture **uvTexture,
		QSize *lumaSize,
		QSize *chromaSize);

	void flush();

private:
	struct Private;
	std::unique_ptr<Private> _private;

};

}

#endif

#endif
