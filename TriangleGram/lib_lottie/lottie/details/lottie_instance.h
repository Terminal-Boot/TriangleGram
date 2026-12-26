#pragma once

#include "lottie/lottie_common.h"

#include <QImage>
#include <QSize>
#include <memory>
#include <string>
#include <vector>

struct TLottieInstance;

namespace Lottie {

class Instance final {
public:
	[[nodiscard]] static std::unique_ptr<Instance> Create(
		const std::string &json,
		const ColorReplacements *replacements);

	Instance(const Instance &other) = delete;
	Instance &operator=(const Instance &other) = delete;
	~Instance();

	[[nodiscard]] QSize size() const {
		return _size;
	}
	[[nodiscard]] double frameRate() const {
		return _frameRate;
	}
	[[nodiscard]] int framesCount() const {
		return _framesCount;
	}

	void renderToPrepared(QImage &to, int index);

private:
	explicit Instance(not_null<TLottieInstance*> instance);

	not_null<TLottieInstance*> _instance;
	std::vector<uint32> _scratch;
	QSize _size;
	double _frameRate = 0.;
	int _framesCount = 0;

};

}
