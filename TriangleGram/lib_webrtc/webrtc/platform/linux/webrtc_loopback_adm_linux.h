#pragma once

#include "webrtc/details/webrtc_openal_adm.h"
#include "webrtc/platform/linux/webrtc_loopback_capture_linux.h"

namespace Webrtc::details {

class AudioDeviceLoopbackLinux : public AudioDeviceOpenAL {
public:
	explicit AudioDeviceLoopbackLinux(webrtc::TaskQueueFactory *taskQueueFactory);

	[[nodiscard]] static bool IsSupported();

private:
	[[nodiscard]] static std::vector<QString> LoopbackCaptureDeviceIds();
};

}
