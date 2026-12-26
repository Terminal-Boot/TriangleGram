#include "webrtc/webrtc_create_adm.h"

#include "webrtc/details/webrtc_openal_adm.h"

#include <api/make_ref_counted.h>
#include <modules/audio_device/include/audio_device_factory.h>

#ifdef WEBRTC_WIN
#include "webrtc/platform/win/webrtc_loopback_adm_win.h"
#elif defined WEBRTC_LINUX
#include "webrtc/platform/linux/webrtc_loopback_adm_linux.h"
#elif defined WEBRTC_MAC
#include "webrtc/platform/mac/webrtc_loopback_adm_mac.h"
#endif

namespace Webrtc {

rtc::scoped_refptr<webrtc::AudioDeviceModule> CreateAudioDeviceModule(
		webrtc::TaskQueueFactory *factory,
		Fn<void(Fn<void(DeviceResolvedId)>)> saveSetDeviceIdCallback) {
	auto result = rtc::make_ref_counted<details::AudioDeviceOpenAL>(factory);
	if (!result || result->Init() != 0) {
		return nullptr;
	}
	saveSetDeviceIdCallback(result->setDeviceIdCallback());
	return result;
}

auto AudioDeviceModuleCreator(
	Fn<void(Fn<void(DeviceResolvedId)>)> saveSetDeviceIdCallback)
-> std::function<AudioDeviceModulePtr(webrtc::TaskQueueFactory*)> {
	return [=](webrtc::TaskQueueFactory *factory) {
		return CreateAudioDeviceModule(factory, saveSetDeviceIdCallback);
	};
}

AudioDeviceModulePtr CreateLoopbackAudioDeviceModule(
		webrtc::TaskQueueFactory* factory) {
#ifdef WEBRTC_WIN
	auto result = rtc::make_ref_counted<details::AudioDeviceLoopbackWin>(
		factory);
	if (result->Init() == 0) {
		return result;
	}
#elif defined WEBRTC_LINUX
	auto result = rtc::make_ref_counted<details::AudioDeviceLoopbackLinux>(
		factory);
	if (result->Init() == 0) {
		return result;
	}
#elif defined WEBRTC_MAC
	auto result = rtc::make_ref_counted<details::AudioDeviceLoopbackMac>(
		factory);
	if (result->Init() == 0) {
		return result;
	}
#endif
	return nullptr;
}

auto LoopbackAudioDeviceModuleCreator()
-> std::function<AudioDeviceModulePtr(webrtc::TaskQueueFactory*)> {
	return CreateLoopbackAudioDeviceModule;
}

bool LoopbackAudioCaptureSupported() {
#ifdef WEBRTC_WIN
	return true;
#elif defined WEBRTC_LINUX
	return details::AudioDeviceLoopbackLinux::IsSupported();
#elif defined WEBRTC_MAC
	return details::AudioDeviceLoopbackMac::IsSupported();
#else
	return false;
#endif
}

}
