#pragma once

namespace Core {
enum class QuitReason;
}

namespace Data {
class LocationPoint;
}

namespace Platform {

void start();
void finish();

inline constexpr auto kUntranslocatedArgument = "-untranslocated";

[[nodiscard]] bool CheckAppTranslocation();

enum class PermissionStatus {
	Granted,
	CanRequest,
	Denied,
};

enum class PermissionType {
	Microphone,
	Camera,
};

enum class SystemSettingsType {
	Audio,
};

void SetApplicationIcon(const QIcon &icon);
[[nodiscard]] QString SingleInstanceLocalServerName(const QString &hash);
[[nodiscard]] bool LocalSocketPeerAllowed(qintptr descriptor);
[[nodiscard]] PermissionStatus GetPermissionStatus(PermissionType type);
void RequestPermission(PermissionType type, Fn<void(PermissionStatus)> resultCallback);
void OpenSystemSettingsForPermission(PermissionType type);
bool OpenSystemSettings(SystemSettingsType type);
void IgnoreApplicationActivationRightNow();
[[nodiscard]] int64 ClipboardChangeCount();
[[nodiscard]] bool AutostartSupported();
void AutostartRequestStateFromSystem(Fn<void(bool)> callback);
void AutostartToggle(bool enabled, Fn<void(bool)> done = nullptr);
[[nodiscard]] bool AutostartSkip();
[[nodiscard]] bool TrayIconSupported();
[[nodiscard]] bool SkipTaskbarSupported();
[[nodiscard]] bool ScreenshotProtectionSupported();
[[nodiscard]] bool AmbientScreenshotProtectionSupported();
void SetWindowScreenshotProtection(not_null<QWidget*> window, bool enabled);
void WriteCrashDumpDetails();
void NewVersionLaunched(int oldVersion);
[[nodiscard]] QImage DefaultApplicationIcon();
[[nodiscard]] QString ApplicationIconName();
[[nodiscard]] bool PreventsQuit(Core::QuitReason reason);
[[nodiscard]] QString ExecutablePathForShortcuts();
void LaunchMaps(const Data::LocationPoint &point, Fn<void()> fail);
[[nodiscard]] QString LocalizedCurrencyName(
	const QString &currency,
	const QString &languageId);

#if QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
[[nodiscard]] std::optional<bool> IsDarkMode();
#endif

namespace ThirdParty {

void start();
void finish();

}
}

#ifdef Q_OS_WIN
#include "platform/win/specific_win.h"
#elif defined Q_OS_MAC
#include "platform/mac/specific_mac.h"
#else
#include "platform/linux/specific_linux.h"
#endif
