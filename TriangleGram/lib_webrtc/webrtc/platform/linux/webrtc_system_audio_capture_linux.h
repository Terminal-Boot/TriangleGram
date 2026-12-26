#pragma once

#include "webrtc/webrtc_system_audio_capture.h"

namespace Webrtc::details {

class SystemAudioCaptureLinux final : public SystemAudioCapture {
public:
	explicit SystemAudioCaptureLinux(SystemAudioSamplesCallback callback);
	~SystemAudioCaptureLinux() override;

	void start() override;
	void stop() override;

	[[nodiscard]] static bool IsSupported();

private:
	SystemAudioSamplesCallback _callback;
	bool _started = false;
};

}
