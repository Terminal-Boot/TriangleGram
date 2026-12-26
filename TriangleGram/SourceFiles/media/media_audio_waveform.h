#pragma once

namespace Media::Audio {

struct Waveform {
	std::vector<uint16> bars;
	uint16 peak = 0;

	[[nodiscard]] bool empty() const {
		return bars.empty();
	}
};

[[nodiscard]] Waveform LoadWaveform(
	const QString &path,
	const QByteArray &bytes,
	int count,
	std::shared_ptr<std::atomic<bool>> cancel = nullptr);

}
