#pragma once

#include "base/basic_types.h"

namespace Ui {

void SetScreenReaderModeDisabled(bool disabled);
[[nodiscard]] bool ScreenReaderModeDisabled();
[[nodiscard]] bool ScreenReaderModeActive();
[[nodiscard]] rpl::producer<bool> ScreenReaderModeActiveValue();

}
