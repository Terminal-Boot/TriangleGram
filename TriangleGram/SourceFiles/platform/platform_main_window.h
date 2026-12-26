#pragma once

#include "window/main_window.h"

namespace Platform {

class MainWindow;

}


#ifdef Q_OS_WIN
#include "platform/win/main_window_win.h"
#elif defined Q_OS_MAC
#include "platform/mac/main_window_mac.h"
#else
#include "platform/linux/main_window_linux.h"
#endif
