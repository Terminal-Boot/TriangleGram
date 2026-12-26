#include "webview/platform/win/webview_win.h"

#include "base/random.h"
#include "base/platform/base_platform_info.h"
#include "webview/platform/win/webview_windows_edge_chromium.h"
#include "webview/platform/win/webview_windows_edge_html.h"

#include <QtGui/QWindow>

namespace Webview {
namespace {

[[nodiscard]] bool SystemTooOld() {
	return !Platform::IsWindows8Point1OrGreater();
}

}

base::unique_qptr<QWindow> MakeFramelessWindow() {
	auto result = base::make_unique_q<QWindow>();
	result->setFlag(Qt::FramelessWindowHint);

	auto format = result->format();
	format.setAlphaBufferSize(0);
	result->setFormat(format);
	return result;
}

Available Availability() {
	if (SystemTooOld()) {
		return Available{
			.error = Available::Error::OldWindows,
			.details = "Please update your system to Windows 8.1 or later.",
		};
	} else if (EdgeChromium::Supported()) {
		return Available{
			.customSchemeRequests = true,
			.customRangeRequests = true,
			.customReferer = true,
		};
	} else if (EdgeHtml::Supported()) {
		return Available{};
	}
	return Available{
		.error = Available::Error::NoWebview2,
		.details = "Please install Microsoft Edge Webview2 Runtime.",
	};
}

bool HiddenSupported() {
	return !SystemTooOld() && EdgeChromium::Supported();
}

bool SupportsEmbedAfterCreate() {
	return !SystemTooOld()
		&& !EdgeChromium::Supported()
		&& EdgeHtml::Supported();
}

bool SeparateStorageIdSupported() {
	return !SystemTooOld() && EdgeChromium::Supported();
}

std::unique_ptr<Interface> CreateInstance(Config config) {
	if (SystemTooOld()) {
		return nullptr;
	} else if (config.mode == WindowMode::Hidden) {
		return EdgeChromium::CreateInstance(std::move(config));
	} else if (auto result = EdgeChromium::CreateInstance(config)) {
		return result;
	}
	return EdgeHtml::CreateInstance(config);
}

std::string GenerateStorageToken() {
	constexpr auto kSize = 16;
	auto result = std::string(kSize, ' ');
	base::RandomFill(result.data(), result.size());
	return result;
}

void ClearStorageDataByToken(const std::string &token) {
}

}
