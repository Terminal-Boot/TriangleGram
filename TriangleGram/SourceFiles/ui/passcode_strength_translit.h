#pragma once

#include <cstdint>

namespace Ui {

[[nodiscard]] bool IsUppercaseCyrillic(char32_t point);
[[nodiscard]] char32_t LowercaseCyrillic(char32_t point);
[[nodiscard]] const char *TransliterateCyrillic(char32_t lowercase);

}
