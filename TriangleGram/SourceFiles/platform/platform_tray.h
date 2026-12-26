#pragma once

namespace Platform {

class Tray;

[[nodiscard]] bool HasMonochromeSetting();

}


#ifdef Q_OS_WIN
#include "platform/win/tray_win.h"
#elif defined Q_OS_MAC
#include "platform/mac/tray_mac.h"
#else
#include "platform/linux/tray_linux.h"
#endif
