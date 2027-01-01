// Optional shortcut target for prebuilt clients that throttle checks across restarts.
#include "core/github_release.h"

#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>

#include <filesystem>
#include <memory>
#include <vector>

namespace {

using HttpHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

int InstalledVersion(const wchar_t *path) {
	const auto size = GetFileVersionInfoSizeW(path, nullptr);
	auto block = std::vector<BYTE>(size);
	VS_FIXEDFILEINFO *info = nullptr;
	UINT length = 0;
	if (!size || !GetFileVersionInfoW(path, 0, size, block.data())
		|| !VerQueryValueW(block.data(), L"\\", reinterpret_cast<void**>(&info), &length)
		|| length < sizeof(*info)) {
		return 0;
	}
	return HIWORD(info->dwFileVersionMS) * 1000000
		+ LOWORD(info->dwFileVersionMS) * 1000
		+ HIWORD(info->dwFileVersionLS);
}

std::optional<bool> Check(int installed) {
	const HttpHandle session(WinHttpOpen(L"TriangleGram/Setup",
		WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0), WinHttpCloseHandle);
	if (!session || !WinHttpSetTimeouts(session.get(), 5000, 5000, 5000, 15000)) {
		return {};
	}
	const HttpHandle host(WinHttpConnect(session.get(), L"github.com",
		INTERNET_DEFAULT_HTTPS_PORT, 0), WinHttpCloseHandle);
	if (!host) {
		return {};
	}
	const HttpHandle request(WinHttpOpenRequest(host.get(), L"GET",
		L"/Terminal-Boot/TriangleGram/releases/latest/download/win-x64.txt",
		nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH),
		WinHttpCloseHandle);
	DWORD status = 0, size = sizeof(status);
	if (!request || !WinHttpSendRequest(request.get(), nullptr, 0, nullptr, 0, 0, 0)
		|| !WinHttpReceiveResponse(request.get(), nullptr)
		|| !WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE
			| WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr)
		|| status != 200) {
		return {};
	}
	char body[12];
	DWORD used = 0;
	while (used < sizeof(body)) {
		DWORD count = 0;
		if (!WinHttpReadData(request.get(), body + used, sizeof(body) - used, &count)) {
			return {};
		} else if (!count) {
			const auto package = Core::Updates::ReleasePackage(
				std::string_view(body, used), installed, "win-x64");
			if (!package) {
				return {};
			}
			return !package->empty();
		}
		used += count;
	}
	return {};
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int) {
	wchar_t path[32768];
	const auto length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
	if (!length || length == ARRAYSIZE(path)) {
		return 1;
	}
	const auto folder = std::filesystem::path(path).parent_path();
	const auto client = folder / L"TriangleGram.exe";
	const auto checkOnly = !wcscmp(args, L"--check-only");
	if (!checkOnly && INT_PTR(ShellExecuteW(nullptr, L"open",
			client.c_str(), nullptr, folder.c_str(), SW_SHOWNORMAL)) <= 32) {
		return 1;
	}
	const auto installed = InstalledVersion(client.c_str());
	if (!installed) {
		return 1;
	}
	const auto newer = Check(installed);
	if (!newer) {
		return 2;
	} else if (!*newer) {
		return 0;
	} else if (checkOnly) {
		return 3;
	}
	const auto russian = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN;
	if (MessageBoxW(nullptr, russian
			? L"Вышла новая версия TriangleGram. Открыть страницу выпуска на GitHub?"
			: L"A new version of TriangleGram is available. Open the release on GitHub?",
			L"TriangleGram", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
		ShellExecuteW(nullptr, L"open",
			L"https://github.com/Terminal-Boot/TriangleGram/releases/latest",
			nullptr, nullptr, SW_SHOWNORMAL);
	}
	return 0;
}
