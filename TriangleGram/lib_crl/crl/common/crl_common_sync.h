#pragma once

#include <crl/crl_semaphore.h>

namespace crl {

template <typename Callable>
inline void sync(Callable &&callable) {
	semaphore waiter;
	async([&] {
		const auto guard = details::finally([&] { waiter.release(); });
		callable();
	});
	waiter.acquire();
}

}
