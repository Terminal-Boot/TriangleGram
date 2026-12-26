#pragma once

#include "base/optional.h"
#include "base/variant.h"
#include <rpl/map.h>
#include <rpl/producer.h>

namespace rpl {

template <
	typename Value,
	typename Error,
	typename GeneratorTest,
	typename GeneratorA,
	typename GeneratorB>
inline auto conditional(
		rpl::producer<bool, Error, GeneratorTest> &&test,
		rpl::producer<Value, Error, GeneratorA> &&a,
		rpl::producer<Value, Error, GeneratorB> &&b) {
	return rpl::combine(
		std::move(test),
		std::move(a),
		std::move(b)
	) | rpl::map([](bool test, Value &&a, Value &&b) {
		return test ? std::move(a) : std::move(b);
	});
}

}
