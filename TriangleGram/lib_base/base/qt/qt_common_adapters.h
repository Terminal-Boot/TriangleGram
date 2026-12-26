#pragma once

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QtGui/QInputDevice>
#else
#include <QtGui/QTouchDevice>
#endif

namespace base {

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
using TouchDevice = QInputDevice::DeviceType;
#else
using TouchDevice = QTouchDevice;
#endif

}
