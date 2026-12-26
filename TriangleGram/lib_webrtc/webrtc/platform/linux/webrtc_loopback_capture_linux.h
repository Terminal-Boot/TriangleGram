#pragma once

#include <crl/crl_time.h>

#include <QtCore/QByteArray>

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace webrtc {
class AudioFrame;
}

namespace Webrtc::details {

[[nodiscard]] bool IsLoopbackCaptureActiveLinux();

void SetLoopbackCaptureActiveLinux(bool active);

void LoopbackCapturePushFarEndLinux(
	crl::time when,
	const QByteArray &samples,
	int frequency,
	int channels);

void SetLoopbackCaptureSamplesCallbackLinux(
	std::function<void(std::vector<uint8_t> &&samples)> callback);

[[nodiscard]] std::optional<crl::time> LoopbackCaptureTakeFarEndLinux(
	webrtc::AudioFrame &to,
	crl::time nearEndWhen);

}
