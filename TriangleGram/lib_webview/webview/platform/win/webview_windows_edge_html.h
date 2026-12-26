#pragma once

#include "webview/platform/win/webview_win.h"

namespace Webview::EdgeHtml {

[[nodiscard]] bool Supported();
[[nodiscard]] std::unique_ptr<Interface> CreateInstance(Config config);

}
