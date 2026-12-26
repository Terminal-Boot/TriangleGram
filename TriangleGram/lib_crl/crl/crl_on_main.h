#pragma once

#include <crl/common/crl_common_config.h>

#ifdef CRL_FORCE_COMMON_QUEUE
#include <crl/common/crl_common_on_main.h>
#elif defined CRL_USE_DISPATCH
#include <crl/dispatch/crl_dispatch_on_main.h>
#else
#include <crl/common/crl_common_on_main.h>
#endif

#include <crl/common/crl_common_on_main_guarded.h>
#include <crl/common/crl_common_on_main_queue.h>
#include <crl/common/crl_common_guards.h>
#include <crl/qt/crl_qt_guards.h>

#ifdef CRL_ENABLE_RPL_INTEGRATION

#include <rpl/producer.h>

namespace crl {

rpl::producer<> on_main_update_requests();

}

#endif
