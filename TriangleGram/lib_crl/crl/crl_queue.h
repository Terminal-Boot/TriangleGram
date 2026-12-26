#pragma once

#include <crl/common/crl_common_config.h>

#ifdef CRL_FORCE_COMMON_QUEUE
#include <crl/common/crl_common_queue.h>
#elif defined CRL_USE_DISPATCH
#include <crl/dispatch/crl_dispatch_queue.h>
#else
#include <crl/common/crl_common_queue.h>
#endif
