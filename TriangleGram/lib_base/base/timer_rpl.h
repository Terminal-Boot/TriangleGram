#pragma once

#include "base/timer.h"

namespace base {

[[nodiscard]] inline auto timer_once(crl::time delay) {
	return rpl::make_producer<>([=](const auto &consumer) {
		auto result = rpl::lifetime();
		result.make_state<base::Timer>([=] {
			consumer.put_next_copy(rpl::empty);
			consumer.put_done();
		})->callOnce(delay);
		return result;
	});
}

[[nodiscard]] inline auto timer_each(crl::time delay) {
	return rpl::make_producer<>([=](const auto &consumer) {
		auto result = rpl::lifetime();
		result.make_state<base::Timer>([=] {
			consumer.put_next_copy(rpl::empty);
		})->callEach(delay);
		return result;
	});
}

}
