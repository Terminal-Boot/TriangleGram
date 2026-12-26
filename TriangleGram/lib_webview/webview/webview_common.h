#pragma once

#include "base/basic_types.h"

#include <QByteArray>
#include <QString>
#include <QColor>

namespace Webview {

enum class WindowMode {
	Embedded,
	External,
	Hidden,
};

enum class WindowStyle {
	Default,
	Frameless,
};

struct StorageId {
	QString path;
	QByteArray token;

	explicit operator bool() const {
		return !path.isEmpty() && !token.isEmpty();
	}
};

[[nodiscard]] inline QByteArray LegacyStorageIdToken() {
	return "<legacy>"_q;
}

struct ThemeParams {
	QColor bodyBg;
	QColor titleBg;
	QColor scrollBg;
	QColor scrollBgOver;
	QColor scrollBarBg;
	QColor scrollBarBgOver;
	QByteArray json;
};

}
