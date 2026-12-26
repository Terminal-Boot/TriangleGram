#pragma once

namespace base {

template <auto fn>
struct custom_delete {
	template <typename T>
	constexpr void operator()(T* value) const {
		if (value) {
			fn(value);
		}
	}
};

}
