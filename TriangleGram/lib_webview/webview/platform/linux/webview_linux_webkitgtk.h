#pragma once

#include "webview/platform/linux/webview_linux.h"

namespace Webview::WebKitGTK {

[[nodiscard]] Available Availability();
[[nodiscard]] bool HiddenSupported();
[[nodiscard]] std::unique_ptr<Interface> CreateInstance(Config config);

int Exec();
void SetSocketPath(const std::string &socketPath);

}
