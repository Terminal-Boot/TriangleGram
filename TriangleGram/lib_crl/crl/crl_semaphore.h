#pragma once

#include <crl/common/crl_common_config.h>

#if defined CRL_USE_DISPATCH
#include <crl/dispatch/crl_dispatch_semaphore.h>
#else
#include <crl/common/crl_common_semaphore.h>
#endif
