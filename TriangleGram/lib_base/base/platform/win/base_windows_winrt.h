#pragma once

#include "base/debug_log.h"

#include <source_location>

#include <Unknwnbase.h>

#pragma warning(push)
#pragma warning(disable:4265)
#include <winrt/base.h>
#pragma warning(pop)

namespace base::WinRT {
namespace details {

template <typename Method>
inline constexpr bool ReturnsVoid = std::is_same_v<
	std::invoke_result_t<Method>,
	void>;

template <typename Method>
using TryResult = std::conditional_t<
	ReturnsVoid<Method>,
	bool,
	std::optional<std::invoke_result_t<Method>>>;

void LogError(
	HRESULT code,
	const QString &message,
	const std::source_location &location);

}

[[nodiscard]] bool Supported();

template <typename Method>
inline details::TryResult<Method> TryNoCheck(
		Method &&method,
		HRESULT *errorCode = nullptr,
		const std::source_location &location
			= std::source_location::current()) noexcept {
	if (errorCode) {
		*errorCode = S_OK;
	}
	const auto fail = [&](HRESULT code, const QString &message) {
		if (errorCode) {
			*errorCode = code;
		}
		details::LogError(code, message, location);
		return details::TryResult<Method>();
	};
	try {
		if constexpr (details::ReturnsVoid<Method>) {
			method();
			return true;
		} else {
			return method();
		}
	} catch (const std::bad_alloc &) {
		return fail(E_OUTOFMEMORY, "Could not allocate (E_OUTOFMEMORY).");
	} catch (const winrt::hresult_error &error) {
		return fail(
			error.code(),
			QString::fromWCharArray(error.message().c_str()));
	} catch (...) {
		return fail(E_FAIL, "Unknown exception.");
	}
}

template <typename Method>
inline details::TryResult<Method> Try(
		Method &&method,
		const std::source_location &location
			= std::source_location::current()) noexcept {
	if (!Supported()) {
		return {};
	}
	return TryNoCheck(std::forward<Method>(method), nullptr, location);
}

template <typename Interface>
auto TryCreateInstance(
		const winrt::guid &clsid,
		uint32_t context = 0x1 ,
		void *outer = nullptr,
		HRESULT *errorCode = nullptr,
		const std::source_location &location = std::source_location::current()) {
	return TryNoCheck([&] {
		return winrt::create_instance<Interface>(clsid, context, outer);
	}, errorCode, location).value_or(winrt::com_ptr<Interface>());
}

}
