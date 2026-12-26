#pragma once

#if defined _MSC_VER || defined __MINGW32__
#define CRL_USE_WINAPI_TIME
#elif defined __APPLE__
#define CRL_USE_MAC_TIME
#else
#define CRL_USE_LINUX_TIME
#endif

#if defined _MSC_VER

#if defined _WIN64
#define CRL_WINAPI_X64
#elif defined _M_IX86
#define CRL_WINAPI_X86
#else
#error "Configuration is not supported."
#endif

#endif

#ifdef CRL_USE_DISPATCH

#ifndef __has_feature
#define __has_feature(x) 0
#endif

#ifndef __has_extension
#define __has_extension __has_feature
#endif

#endif

#if __has_include(<rpl/producer.h>)
#define CRL_ENABLE_RPL_INTEGRATION
#endif
