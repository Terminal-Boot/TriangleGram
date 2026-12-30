#pragma once

#include "scheme.h"

#include <QtCore/QString>

namespace TriangleGram {

inline constexpr auto kTelegramCoreVersion = "7.6.0";

[[nodiscard]] inline QString CoreVersionText() {
	return QStringLiteral("Telegram Core %1 · API %2")
		.arg(QString::fromLatin1(kTelegramCoreVersion))
		.arg(MTP::details::kCurrentLayer);
}

}
