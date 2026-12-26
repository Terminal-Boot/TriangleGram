#include "base/platform/base_platform_network_reachability.h"

namespace base::Platform {

std::unique_ptr<NetworkReachability> NetworkReachability::Create() {
	return nullptr;
}

}
