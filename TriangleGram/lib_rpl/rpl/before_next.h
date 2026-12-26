#pragma once

#include <rpl/producer.h>
#include <rpl/filter.h>

namespace rpl {

template <typename SideEffect>
inline auto before_next(SideEffect &&method) {
	return filter([method = std::forward<SideEffect>(method)](
			const auto &value) {
		details::callable_invoke(method, value);
		return true;
	});
}

}
