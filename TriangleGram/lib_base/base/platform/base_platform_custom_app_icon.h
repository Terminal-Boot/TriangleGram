#pragma once

class QString;

namespace base::Platform {

#ifdef Q_OS_MAC

std::optional<uint64> SetCustomAppIcon(QImage image);
std::optional<uint64> SetCustomAppIcon(const QString &path);
std::optional<uint64> CurrentCustomAppIconDigest();
bool ClearCustomAppIcon();

#else

inline std::optional<uint64> SetCustomAppIcon(QImage image) {
	return std::nullopt;
}

inline std::optional<uint64> SetCustomAppIcon(const QString &path) {
	return std::nullopt;
}

inline std::optional<uint64> CurrentCustomAppIconDigest() {
	return std::nullopt;
}

inline bool ClearCustomAppIcon() {
	return false;
}

#endif

}
