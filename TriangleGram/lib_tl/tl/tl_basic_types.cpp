#include "tl/tl_basic_types.h"

namespace tl {

QString utf16(const QByteArray &v) {
	return QString::fromUtf8(v);
}

}
