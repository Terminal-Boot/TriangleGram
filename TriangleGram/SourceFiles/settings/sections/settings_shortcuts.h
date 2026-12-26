#pragma once

#include "settings/settings_type.h"

namespace Shortcuts {
enum class Command;
}

namespace Window {
class SessionController;
}

namespace Settings {

[[nodiscard]] Type ShortcutsId();
[[nodiscard]] QString ShortcutsHighlightId(::Shortcuts::Command command);

}
