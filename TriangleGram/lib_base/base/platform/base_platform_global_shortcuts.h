#pragma once

#include "base/global_shortcuts_generic.h"

class QKeyEvent;

namespace base::Platform::GlobalShortcuts {

[[nodiscard]] bool Available();
[[nodiscard]] bool Allowed();

void Start(Fn<void(GlobalShortcutKeyGeneric descriptor, bool down)> process);
void Stop();

[[nodiscard]] QString KeyName(GlobalShortcutKeyGeneric descriptor);

[[nodiscard]] bool IsToggleFullScreenKey(not_null<QKeyEvent*> e);

}
