#include <crl/winapi/crl_winapi_async.h>

#ifdef CRL_USE_WINAPI

#include <concrt.h>

namespace crl::details {

void async_plain(void (*callable)(void*), void *argument) {
	Concurrency::CurrentScheduler::ScheduleTask(callable, argument);
}

}

#endif
