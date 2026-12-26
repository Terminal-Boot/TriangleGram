#pragma once

#include "base/flags.h"

#if defined Q_OS_WIN \
	&& (QT_VERSION < QT_VERSION_CHECK(6, 0, 0) \
		|| defined DESKTOP_APP_QT6_ANGLE)
#define DESKTOP_APP_USE_ANGLE
#endif

class QOpenGLContext;
class QWidget;

namespace Ui::GL {

enum class Backend {
	Raster,
	OpenGL,
	QRhi,
};

struct Capabilities {
	bool supported = false;
	bool transparency = false;
};

struct RhiCapabilities {
	bool supported = false;
	bool compute = false;
	bool vulkan = false;
};

extern const char kOptionUseQtRhi[];
extern const char kOptionForceANGLE[];
extern const char kOptionEnableVulkanRhi[];

[[nodiscard]] Capabilities CheckCapabilities(QWidget *widget = nullptr);
[[nodiscard]] Backend ChooseBackendDefault(Capabilities capabilities);

[[nodiscard]] bool WidgetsRhiEnabled();
[[nodiscard]] bool WidgetsRhiSupported();
[[nodiscard]] bool WidgetsRhiVulkan();
[[nodiscard]] RhiCapabilities CheckRhiCapabilities();

void ForceDisable(bool disable);

void DetectLastCheckCrash();
[[nodiscard]] bool LastCrashCheckFailed();
void CrashCheckFinish();
void CrashCheckFirstFrame(not_null<QWidget*> window);

#ifdef DESKTOP_APP_USE_ANGLE
enum class ANGLE {
	Auto,
	D3D9,
	D3D11,
	D3D11on12,
};

void ConfigureANGLE();
void ChangeANGLE(ANGLE backend);
[[nodiscard]] ANGLE CurrentANGLE();
#endif

}
