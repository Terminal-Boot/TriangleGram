#pragma once

#include "ui/ph.h"

namespace ph {

extern phrase lng_spellchecker_submenu;
extern phrase lng_spellchecker_add;
extern phrase lng_spellchecker_remove;
extern phrase lng_spellchecker_ignore;

}

namespace Spellchecker {


inline constexpr auto kPhrasesCount = 4;

inline void SetPhrases(ph::details::phrase_value_array<kPhrasesCount> data) {
	ph::details::set_values(std::move(data));
}


[[nodiscard]] QString WorkingDirPath();
void SetWorkingDirPath(const QString &path);

}
