#pragma once

namespace Platform {


}


#if defined Q_OS_WINRT || defined Q_OS_WIN
#include "platform/win/launcher_win.h"
#elif defined Q_OS_MAC
#include "platform/mac/launcher_mac.h"
#else
#include "platform/linux/launcher_linux.h"
#endif
