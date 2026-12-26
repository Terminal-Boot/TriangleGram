#pragma once

#include "webrtc/webrtc_system_audio_capture.h"

#include <memory>

namespace Webrtc::details {

class SystemAudioCaptureMac final : public SystemAudioCapture {
public:
	explicit SystemAudioCaptureMac(SystemAudioSamplesCallback callback);
	~SystemAudioCaptureMac() override;

	void start() override;
	void stop() override;

	[[nodiscard]] static bool IsSupported();

private:
	struct Impl;
	std::unique_ptr<Impl> _impl;

};

}
