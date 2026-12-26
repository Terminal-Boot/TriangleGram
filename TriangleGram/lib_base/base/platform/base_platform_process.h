#pragma once

#include "base/basic_types.h"

#include <QtGui/QWindow>

namespace base::Platform {

void ActivateProcessWindow(int64 pid, WId windowId);
void ActivateThisProcessWindow(WId windowId);

}
