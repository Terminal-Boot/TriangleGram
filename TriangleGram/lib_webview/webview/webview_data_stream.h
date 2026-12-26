#pragma once

#include <cinttypes>
#include <string>

namespace Webview {

class DataStream {
public:
	virtual ~DataStream() = default;

	[[nodiscard]] virtual std::int64_t size() = 0;
	[[nodiscard]] virtual std::string mime() = 0;

	virtual std::int64_t seek(int origin, std::int64_t position) = 0;
	virtual std::int64_t read(void *buffer, std::int64_t requested) = 0;
};

}
