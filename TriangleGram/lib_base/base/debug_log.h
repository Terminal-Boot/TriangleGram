#pragma once

#include "base/assertion.h"

#include <QtCore/QString>

namespace base {

void LogWriteMain(const QString &message);
void LogWriteDebug(const QString &message, const char *file, int line);
[[nodiscard]] bool LogSkipDebug();

[[nodiscard]] QString LogProfilePrefix();

}

#define LOG(message) (::base::LogWriteMain(QString message))

#define PROFILE_LOG(message) {\
	if (!::base::LogSkipDebug()) {\
		::base::LogWriteMain(::base::LogProfilePrefix() + QString message);\
	}\
}

#define DEBUG_LOG(message) {\
	if (!::base::LogSkipDebug()) {\
		::base::LogWriteDebug(QString message, SOURCE_FILE_BASENAME, __LINE__);\
	}\
}
