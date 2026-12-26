#pragma once

namespace FFmpeg {
class Packet;
}

namespace Media {
namespace Streaming {

struct Stream;
enum class Error;

class FileDelegate {
public:
	[[nodiscard]] virtual Mode fileOpenMode() = 0;
	[[nodiscard]] virtual bool fileReady(
		int headerSize,
		Stream &&video,
		Stream &&audio) = 0;
	virtual void fileError(Error error) = 0;
	virtual void fileWaitingForData() = 0;
	virtual void fileFullInCache(bool fullInCache) = 0;

	virtual void fileProcessEndOfFile() = 0;
	[[nodiscard]] virtual bool fileProcessPackets(
		base::flat_map<int, std::vector<FFmpeg::Packet>> &packets) = 0;
	[[nodiscard]] virtual bool fileReadMore() = 0;
};

}
}
