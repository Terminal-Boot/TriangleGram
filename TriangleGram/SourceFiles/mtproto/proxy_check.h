#pragma once

#include "mtproto/mtproto_proxy_data.h"

#include <rpl/lifetime.h>

namespace MTP {

class Instance;

struct ProxyCheckResult {
	enum class State {
		NotTested,
		Unavailable,
		Available,
	};

	State state = State::NotTested;
	int ping = 0;
};

[[nodiscard]] rpl::lifetime StartProxyCheck(
	not_null<Instance*> mtproto,
	const ProxyData &proxy,
	bool tryIPv6,
	Fn<void(ProxyCheckResult)> done,
	crl::time timeout = 0);

}
