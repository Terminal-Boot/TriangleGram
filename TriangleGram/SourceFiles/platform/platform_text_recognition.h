#pragma once

namespace Platform {
namespace TextRecognition {

struct RectWithText {
	QString text;
	QRect rect;
	std::vector<QRect> glyphs;
};

struct Result {
	std::vector<RectWithText> items;
	QSize coordinateSize;
	bool success = false;

	inline operator bool() const {
		return success;
	}
};

[[nodiscard]] bool IsAvailable();
[[nodiscard]] Result RecognizeText(const QImage &image);

}
}


#if defined Q_OS_WINRT || defined Q_OS_WIN
#include "platform/win/text_recognition_win.h"
#elif defined Q_OS_MAC
#include "platform/mac/text_recognition_mac.h"
#else
#include "platform/linux/text_recognition_linux.h"
#endif