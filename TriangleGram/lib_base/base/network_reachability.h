#pragma once

namespace base {

class NetworkReachability final {
public:
	NetworkReachability();
	~NetworkReachability();

	[[nodiscard]] static std::shared_ptr<NetworkReachability> Instance();

	[[nodiscard]] bool available() const;
	[[nodiscard]] rpl::producer<bool> availableChanges() const;
	[[nodiscard]] rpl::producer<bool> availableValue() const;

private:
	struct Private;
	const std::unique_ptr<Private> _private;
};

}
