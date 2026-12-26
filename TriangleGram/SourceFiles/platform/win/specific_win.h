#pragma once

#include "platform/platform_specific.h"

#include <windows.h>

namespace Platform {

inline bool CheckAppTranslocation() {
	return true;
}

inline void IgnoreApplicationActivationRightNow() {
}

inline int64 ClipboardChangeCount() {
	return 0;
}

inline bool TrayIconSupported() {
	return true;
}

inline bool SkipTaskbarSupported() {
	return true;
}

inline bool PreventsQuit(Core::QuitReason reason) {
	return false;
}

inline void ActivateThisProcess() {
}

void SetWindowPriority(not_null<QWidget*> window, uint32 priority);

[[nodiscard]] uint64 ActivationWindowId(not_null<QWidget*> window);

void ActivateOtherProcess(uint64 processId, uint64 windowId);

[[nodiscard]] bool WaitForProcessExit(uint64 processId, crl::time timeout);

inline bool LocalSocketPeerAllowed(qintptr) {
	return true;
}

inline QString ApplicationIconName() {
	return {};
}

inline QString ExecutablePathForShortcuts() {
	return cExeDir() + cExeName();
}

namespace ThirdParty {

void start();

}
}

inline void psCheckLocalSocket(const QString &) {
}

QString psAppDataPath();
QString psAppDataPathOld();
void psSendToMenu(bool send, bool silent = false);

int psCleanup();
int psFixPrevious();

inline QByteArray psDownloadPathBookmark(const QString &path) {
	return QByteArray();
}
inline void psDownloadPathEnableAccess() {
}
