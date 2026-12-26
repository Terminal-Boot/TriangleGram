#pragma once

#include <crl/common/crl_common_object_async.h>
#include <crl/crl_queue.h>

namespace crl {
namespace details {

class queue_policy {
protected:
	template <typename Callable>
	void async_plain(Callable &&callable) const;

	template <typename Callable>
	void async_releasing(Callable &&callable) const;

private:
	mutable crl::queue _queue;

};

template <typename Callable>
void queue_policy::async_plain(Callable &&callable) const {
	_queue.async(std::forward<Callable>(callable));
}

template <typename Callable>
void queue_policy::async_releasing(Callable &&callable) const {
	async_plain(std::forward<Callable>(callable));
}

}

template <typename Type>
using weak_on_queue = details::weak_async<details::queue_policy, Type>;

template <typename Type>
using object_on_queue = details::object_async<details::queue_policy, Type>;

}
