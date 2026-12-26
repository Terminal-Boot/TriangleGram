#pragma once

#include <crl/common/crl_common_config.h>

#ifdef CRL_USE_TMC

#include <crl/common/crl_common_utils.h>
#include <crl/common/crl_common_sync.h>

#include <tmc/ex_cpu.hpp>
#include <tmc/sync.hpp>

namespace crl::details {

inline void ensure_tmc_cpu_executor_init() {
    static int once = (tmc::cpu_executor().init(), 0);
    (void)once;
}

template <typename Callable>
inline void async_any(Callable &&callable) {
    ensure_tmc_cpu_executor_init();
    tmc::post(tmc::cpu_executor(), std::forward<Callable>(callable));
}

inline void async_plain(void (*callable)(void*), void *argument) {
    async_any([=] {
        callable(argument);
    });
}

}

namespace crl {

template <
    typename Callable,
    typename Return = decltype(std::declval<Callable>()())>
inline void async(Callable &&callable) {
    details::async_any(std::forward<Callable>(callable));
}

}

#endif
