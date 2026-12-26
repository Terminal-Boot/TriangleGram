#include "spellcheck/third_party/language_cld3.h"

#include <nnet_language_identifier.h>

namespace Platform::Language {

LanguageId Recognize(QStringView text) {
	using chrome_lang_id::NNetLanguageIdentifier;

	constexpr auto kMinNumBytes = 0;
	constexpr auto kMaxNumBytes = 1000;
	constexpr auto kMaxLangs = 3;

	static thread_local auto lang_id = NNetLanguageIdentifier(
		kMinNumBytes,
		kMaxNumBytes);
	const auto string = text.toUtf8().toStdString();
	const auto results = lang_id.FindTopNMostFreqLangs(string, kMaxLangs);

	auto maxRatio = 0.;
	auto final = NNetLanguageIdentifier::Result();
	for (const auto &result : results) {
		const auto ratio = result.probability * result.proportion;
		if (ratio > maxRatio) {
			maxRatio = ratio;
			final = result;
		}
	}
	if (final.language == NNetLanguageIdentifier::kUnknown) {
		return {};
	}
	return { QLocale(QString::fromStdString(final.language)).language() };
}

}
