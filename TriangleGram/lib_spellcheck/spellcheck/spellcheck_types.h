#pragma once

#include <QtCore/QLocale>

using MisspelledWord = std::pair<int, int>;
using MisspelledWords = std::vector<MisspelledWord>;

struct LanguageId {
	QLocale::Language value = QLocale::AnyLanguage;

	[[nodiscard]] static LanguageId FromName(const QString &name) {
		auto exact = QLocale(name);
		return {
			((exact.language() == QLocale::C)
				? QLocale(name.mid(0, 2))
				: exact).language()
		};
	}

	[[nodiscard]] QLocale::Language language() const {
		return (value == QLocale::C) ? QLocale::English : value;
	}
	[[nodiscard]] QLocale locale() const {
		return QLocale(language());
	}
	[[nodiscard]] QString name() const {
		return locale().name();
	}
	[[nodiscard]] QString twoLetterCode() const {
		return name().toLower().mid(0, 2);
	}

	[[nodiscard]] bool known() const noexcept {
		return (value != QLocale::AnyLanguage);
	}
	explicit operator bool() const noexcept {
		return known();
	}

	friend inline constexpr auto operator<=>(
			LanguageId a,
			LanguageId b) noexcept {
		return (a.value == QLocale::C ? QLocale::English : a.value)
			<=> (b.value == QLocale::C ? QLocale::English : b.value);
	}
	friend inline constexpr bool operator==(
			LanguageId a,
			LanguageId b) noexcept {
		return (a <=> b) == 0;
	}
};
