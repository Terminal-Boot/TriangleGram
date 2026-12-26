#pragma once

using TranslateProviderMacSwiftCallback = void(*)(
	void *context,
	const char *translatedTextUtf8,
	const char *errorUtf8);

extern "C" {

[[nodiscard]] bool TranslateProviderMacSwiftIsAvailable();

void TranslateProviderMacSwiftTranslate(
	const char *sourceTextUtf8,
	const char *targetLanguageCodeUtf8,
	void *context,
	TranslateProviderMacSwiftCallback callback);

}
