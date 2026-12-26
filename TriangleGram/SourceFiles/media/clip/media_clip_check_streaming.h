#pragma once

namespace Core {
class FileLocation;
}

namespace Media {
namespace Clip {

bool CheckStreamingSupport(
	const Core::FileLocation &location,
	QByteArray data);

}
}
