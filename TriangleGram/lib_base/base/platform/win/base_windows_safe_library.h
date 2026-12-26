#pragma once

#include <windows.h>


namespace base::Platform {
namespace details {

[[nodiscard]] void *LoadMethodRaw(HINSTANCE library, LPCSTR name, WORD id);
void ReportLoadFailure(HINSTANCE library, LPCSTR name, DWORD id);

}

void InitDynamicLibraries();

HINSTANCE SafeLoadLibrary(LPCWSTR name, bool required = false);

template <typename Function>
bool LoadMethod(HINSTANCE library, LPCSTR name, Function &f, WORD id = 0) {
	if (!library) {
		return false;
	} else if (const auto ptr = details::LoadMethodRaw(library, name, id)) {
		f = reinterpret_cast<Function>(ptr);
		return true;
	}
	f = nullptr;
	details::ReportLoadFailure(library, name, id);
	return false;
}

}
