#pragma once

#ifdef Q_OS_MAC
#include "platform/mac/file_bookmark_mac.h"
#else

namespace Platform {

class FileBookmark {
public:
	FileBookmark(const QByteArray &bookmark) {
	}
	bool check() const {
		return true;
	}
	bool enable() const {
		return true;
	}
	void disable() const {
	}
	const QString &name(const QString &original) const {
		return original;
	}
	QByteArray bookmark() const {
		return QByteArray();
	}

};

[[nodiscard]] inline QByteArray PathBookmark(const QString &path) {
	return QByteArray();
}

}

#endif
