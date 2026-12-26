#include "base/qt/qt_possible_keys.h"

#include <QtGui/QKeyEvent>

#ifndef DESKTOP_APP_DISABLE_PRIVATE_QT_API
#include <private/qkeymapper_p.h>
#endif

namespace base {

QList<PossibleKey> PossibleKeys(not_null<QKeyEvent*> e) {
#ifndef DESKTOP_APP_DISABLE_PRIVATE_QT_API
	return QKeyMapper::possibleKeys(e);
#elif QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
	return { e->keyCombination() };
#else
	return { int(e->modifiers()) | e->key() };
#endif
}

}
