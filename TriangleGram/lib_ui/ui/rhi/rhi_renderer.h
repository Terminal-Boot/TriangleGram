#pragma once

#include <QtGui/QColor>

class QRhi;
class QRhiRenderTarget;
class QRhiCommandBuffer;

namespace Ui::Rhi {

class Renderer {
public:
	virtual void initialize(
		QRhi *rhi,
		QRhiRenderTarget *rt,
		QRhiCommandBuffer *cb) {
	}

	virtual void render(
		QRhi *rhi,
		QRhiRenderTarget *rt,
		QRhiCommandBuffer *cb) = 0;

	virtual void renderOffscreen(
		QRhi *rhi,
		QRhiRenderTarget *rt,
		QRhiCommandBuffer *cb) {
	}
	virtual void renderOnscreen(
		QRhi *rhi,
		QRhiRenderTarget *rt,
		QRhiCommandBuffer *cb) {
	}

	virtual void releaseResources() {
	}

	[[nodiscard]] virtual QColor rhiClearColor() {
		return Qt::transparent;
	}

	virtual ~Renderer() = default;
};

}
