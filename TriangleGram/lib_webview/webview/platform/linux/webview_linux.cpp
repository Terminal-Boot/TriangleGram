#include "webview/platform/linux/webview_linux.h"

#include "base/random.h"
#include "webview/platform/linux/webview_linux_webkitgtk.h"

namespace Webview {

Available Availability() {
	return WebKitGTK::Availability();
}

bool HiddenSupported() {
	return WebKitGTK::HiddenSupported();
}

bool SupportsEmbedAfterCreate() {
	return true;
}

bool SeparateStorageIdSupported() {
	return true;
}

std::unique_ptr<Interface> CreateInstance(Config config) {
	return WebKitGTK::CreateInstance(std::move(config));
}

std::string GenerateStorageToken() {
	constexpr auto kSize = 16;
	auto result = std::string(kSize, ' ');
	base::RandomFill(result.data(), result.size());
	return result;
}

void ClearStorageDataByToken(const std::string &token) {
}

bool DeferTemporaryStorageRemoval(const QString &path) {
	return false;
}

void ClearStaleTemporaryStorage() {
}

}
