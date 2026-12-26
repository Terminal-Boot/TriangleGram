#include "webrtc/webrtc_system_audio_capture.h"

#ifdef WEBRTC_LINUX
#include "webrtc/platform/linux/webrtc_system_audio_capture_linux.h"
#elif defined WEBRTC_MAC
#include "webrtc/platform/mac/webrtc_system_audio_capture_mac.h"
#endif

#include <utility>

namespace Webrtc {

bool SystemAudioCaptureSupported() {
#ifdef WEBRTC_LINUX
	return details::SystemAudioCaptureLinux::IsSupported();
#elif defined WEBRTC_MAC
	return details::SystemAudioCaptureMac::IsSupported();
#else
	return false;
#endif
}

std::unique_ptr<SystemAudioCapture> CreateSystemAudioCapture(
		SystemAudioSamplesCallback callback) {
#ifdef WEBRTC_LINUX
	if (!details::SystemAudioCaptureLinux::IsSupported()) {
		return nullptr;
	}
	return std::make_unique<details::SystemAudioCaptureLinux>(
		std::move(callback));
#elif defined WEBRTC_MAC
	if (!details::SystemAudioCaptureMac::IsSupported()) {
		return nullptr;
	}
	return std::make_unique<details::SystemAudioCaptureMac>(
		std::move(callback));
#else
	return nullptr;
#endif
}

}
