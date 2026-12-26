#pragma once

#include "spellcheck/spellcheck_types.h"

namespace Platform::Language {

[[nodiscard]] LanguageId Recognize(QStringView text);

}
