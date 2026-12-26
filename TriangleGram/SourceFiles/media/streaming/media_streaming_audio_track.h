#pragma once

#include "media/streaming/media_streaming_utility.h"

namespace Media {
namespace Streaming {

class AudioTrack final {
public:
	AudioTrack(
		const PlaybackOptions &options,
		Stream &&stream,
		AudioMsgId audioId,
		FnMut<void(const Information &)> ready,
		Fn<void(Error)> error);

	void pause(crl::time time);
	void resume(crl::time time);

	void stop();

	void setSpeed(float64 speed);
	void setVolume(float64 volume);
	[[nodiscard]] rpl::producer<> waitingForData() const;

	[[nodiscard]] rpl::producer<crl::time> playPosition();

	[[nodiscard]] int streamIndex() const;
	[[nodiscard]] AVRational streamTimeBase() const;
	[[nodiscard]] crl::time streamDuration() const;

	void process(std::vector<FFmpeg::Packet> &&packets);
	void waitForData();

	~AudioTrack();

private:
	[[nodiscard]] bool initialized() const;
	[[nodiscard]] bool tryReadFirstFrame(FFmpeg::Packet &&packet);
	[[nodiscard]] bool fillStateFromFrame();
	[[nodiscard]] bool processFirstFrame();
	void mixerInit();
	void mixerEnqueue(gsl::span<FFmpeg::Packet> packets);
	void mixerForceToBuffer();
	void callReady();

	PlaybackOptions _options;

	Stream _stream;
	const AudioMsgId _audioId;
	bool _readTillEnd = false;

	FnMut<void(const Information &)> _ready;
	const Fn<void(Error)> _error;

	crl::time _startedPosition = kTimeUnknown;

	rpl::lifetime _subscription;
	rpl::event_stream<> _waitingForData;
	rpl::variable<crl::time> _playPosition;

	FFmpeg::FramePointer _initialSkippingFrame;

};

}
}
