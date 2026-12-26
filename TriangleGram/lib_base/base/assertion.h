#pragma once

#include <cstdlib>

#include <gsl/assert>

namespace base {
namespace assertion {

void log(const char *message, const char *file, int line);

inline constexpr void noop() {
}

[[noreturn]] inline void fail(
		const char *message,
		const char *file,
		int line) {
	log(message, file, line);

	volatile auto nullptr_value = (int*)nullptr;
	*nullptr_value = 0;

	std::abort();
}

constexpr const char* extract_basename(const char* path, size_t size) {
	while (size != 0 && path[size - 1] != '/' && path[size - 1] != '\\') {
		--size;
	}
	return path + size;
}

}
}

#if defined(__clang__) || defined(__GNUC__)
#define AssertUnlikelyHelper(x) __builtin_expect(!!(x), 0)
#else
#define AssertUnlikelyHelper(x) (!!(x))
#endif

#define AssertValidationCondition(condition, message, file, line)\
	((AssertUnlikelyHelper(!(condition)))\
		? ::base::assertion::fail(message, file, line)\
		: ::base::assertion::noop())

#define SOURCE_FILE_BASENAME (::base::assertion::extract_basename(\
	__FILE__,\
	sizeof(__FILE__)))

#define AssertCustom(condition, message) (AssertValidationCondition(\
	condition,\
	message,\
	SOURCE_FILE_BASENAME,\
	__LINE__))
#define Assert(condition) AssertCustom(condition, "\"" #condition "\"")

#ifdef Expects
#undef Expects
#endif
#define Expects(condition) (AssertValidationCondition(\
	condition,\
	"\"" #condition "\"",\
	SOURCE_FILE_BASENAME,\
	__LINE__))

#ifdef Ensures
#undef Ensures
#endif
#define Ensures(condition) (AssertValidationCondition(\
	condition,\
	"\"" #condition "\"",\
	SOURCE_FILE_BASENAME,\
	__LINE__))

#ifdef Unexpected
#undef Unexpected
#endif
#define Unexpected(message) (::base::assertion::fail(\
	"Unexpected: " message,\
	SOURCE_FILE_BASENAME,\
	__LINE__))

#ifdef _DEBUG
#define AssertIsDebug(...)
#endif
