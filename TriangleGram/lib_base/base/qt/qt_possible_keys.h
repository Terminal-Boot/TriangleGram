#pragma once

#include <QtCore/QList>

class QKeyEvent;

namespace base {

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
using PossibleKey = QKeyCombination;
#else
using PossibleKey = int;
#endif

[[nodiscard]] QList<PossibleKey> PossibleKeys(not_null<QKeyEvent*> e);

}
