#pragma once

#include "spellcheck/spellcheck_types.h"

#include <QLocale>

namespace Spellchecker {

constexpr auto kMaxWordSize = 99;

QChar::Script LocaleToScriptCode(const QString &locale);
QChar::Script WordScript(QStringView word);
bool IsWordSkippable(
	QStringView word,
	bool checkSupportedScripts = true);

[[nodiscard]] QString NormalizeApostrophes(const QString &word);

MisspelledWords RangesFromText(
	const QString &text,
	Fn<bool(const QString &word)> filterCallback);

[[nodiscard]] MisspelledWord WordAtPosition(
	Fn<QChar(int)> at,
	int length,
	int position);

bool CheckSkipAndSpell(const QString &word);

QLocale LocaleFromLangId(int langId);

void UpdateSupportedScripts(std::vector<QString> languages);
rpl::producer<> SupportedScriptsChanged();

}
