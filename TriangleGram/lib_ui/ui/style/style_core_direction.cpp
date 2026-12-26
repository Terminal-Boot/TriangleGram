#include "ui/style/style_core_direction.h"

#include "ui/text/text_entity.h"

namespace style {
namespace {

bool RightToLeftValue = false;

}

bool RightToLeft() {
	return RightToLeftValue;
}

void SetRightToLeft(bool rtl) {
	RightToLeftValue = rtl;
}

}

namespace st {

QString wrap_rtl(const QString &text) {
	const auto wrapper = QChar(rtl() ? 0x200F : 0x200E);

	auto result = QString();
	result.reserve(text.size() + 3);
	result
		.append(wrapper)
		.append(QChar(0x2068))
		.append(text)
		.append(QChar(0x2069));
	return result;
}

TextWithEntities wrap_rtl(const TextWithEntities &text) {
	const auto wrapper = QChar(rtl() ? 0x200F : 0x200E);

	auto result = TextWithEntities();
	result.reserve(text.text.size() + 3, text.entities.size());
	result
		.append(wrapper)
		.append(QChar(0x2068))
		.append(text)
		.append(QChar(0x2069));
	return result;
}

}
