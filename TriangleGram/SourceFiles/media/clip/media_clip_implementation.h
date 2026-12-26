#pragma once

#include <QtCore/QBuffer>
#include <QtCore/QFile>

namespace Core {
class FileLocation;
}

namespace Media {
namespace Clip {
namespace internal {

class ReaderImplementation {
public:
	ReaderImplementation(Core::FileLocation *location, QByteArray *data)
	: _location(location)
	, _data(data) {
	}
	enum class Mode {
		Silent,
		Inspecting,
	};

	enum class ReadResult {
		Success,
		Error,
		EndOfFile,
	};
	virtual ReadResult readFramesTill(crl::time frameMs, crl::time systemMs) = 0;

	virtual crl::time frameRealTime() const = 0;
	virtual crl::time framePresentationTime() const = 0;

	virtual bool renderFrame(
		QImage &to,
		bool &hasAlpha,
		int &index,
		const QSize &size) = 0;

	virtual crl::time durationMs() const = 0;

	virtual bool start(Mode mode, crl::time &positionMs) = 0;

	virtual ~ReaderImplementation() {
	}
	int64 dataSize() const {
		return _dataSize;
	}

protected:
	Core::FileLocation *_location = nullptr;
	QByteArray *_data = nullptr;
	QFile _file;
	QBuffer _buffer;
	QIODevice *_device = nullptr;
	int64 _dataSize = 0;

	void initDevice();

};

}
}
}
