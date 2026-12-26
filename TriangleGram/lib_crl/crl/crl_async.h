#pragma once

#include <crl/common/crl_common_config.h>

#if defined CRL_USE_WINAPI
#include <crl/winapi/crl_winapi_async.h>
#elif defined CRL_USE_DISPATCH
#include <crl/dispatch/crl_dispatch_async.h>
#elif defined CRL_USE_TMC
#include <crl/tmc/crl_tmc_async.h>
#elif defined CRL_USE_QT
#include <crl/qt/crl_qt_async.h>
#else
#error "Configuration is not supported."
#endif
