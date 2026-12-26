#pragma once

#include <rpl/producer.h>

namespace rpl {
namespace details {

struct type_erased_t {
	template <typename Value, typename Error, typename Generator>
	producer<Value, Error> operator()(
			producer<Value, Error, Generator> &&initial) const {
		return std::move(initial);
	}
};

}

inline constexpr details::type_erased_t type_erased{};

}
