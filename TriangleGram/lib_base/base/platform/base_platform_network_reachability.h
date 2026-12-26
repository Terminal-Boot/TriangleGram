#pragma once

namespace base::Platform {

class NetworkReachability {
public:
	virtual ~NetworkReachability() = default;

	static std::unique_ptr<NetworkReachability> Create();

	[[nodiscard]] virtual rpl::producer<bool> availableValue() const = 0;
};

}
