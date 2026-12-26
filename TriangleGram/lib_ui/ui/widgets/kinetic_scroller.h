#pragma once

#include <QtCore/QtGlobal>

namespace Ui {

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0) && !defined DESKTOP_APP_DISABLE_PRIVATE_QT_API
extern const char kOptionKineticScroller[];
#endif

}
