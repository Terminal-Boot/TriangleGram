#include <crl/crl_queue.h>

#ifdef CRL_USE_COMMON_QUEUE

#include <crl/crl_async.h>
#include <crl/crl_fp_exceptions.h>

namespace crl {

queue::queue() = default;

queue::queue(main_queue_processor processor) : _main_processor(processor) {
}

void queue::wake_async() {
	(_main_processor ? _main_processor : details::async_plain)(
		ProcessCallback,
		static_cast<void*>(this));
}

void queue::process() {
	if (_list.process() && !_list.try_idle()) {
		wake_async();
	}
}

void queue::ProcessCallback(void *that) {
#ifdef CRL_THROW_FP_EXCEPTIONS
	static thread_local const bool kInited = [] {
		toggle_fp_exceptions(true);
		return true;
	}();
#endif

	static_cast<queue*>(that)->process();
}

}

#endif
