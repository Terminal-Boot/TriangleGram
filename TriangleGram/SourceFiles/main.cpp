
// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.
#include "core/launcher.h"
#include <charconv>
#include <string_view>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

extern "C" {
#include <openssl/crypto.h>
}

int main(int argc, char *argv[]) {
#ifdef Q_OS_WIN
	for (auto i = 1; i < argc; ++i) {
		if (std::string_view(argv[i]) != "-waitparent") {
			continue;
		}
		if (i + 2 >= argc) {
			return 1;
		}
		auto pid = DWORD();
		auto creationTime = uint64_t();
		const auto parse = [](const char *text, auto &value) {
			const auto input = std::string_view(text);
			const auto [end, error] = std::from_chars(
				input.data(), input.data() + input.size(), value);
			return error == std::errc() && end == input.data() + input.size();
		};
		if (!parse(argv[i + 1], pid) || !pid
			|| !parse(argv[i + 2], creationTime)) {
			return 1;
		}
		const auto parent = OpenProcess(
			SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
		if (parent) {
			auto created = FILETIME();
			auto exited = FILETIME();
			auto kernel = FILETIME();
			auto user = FILETIME();
			const auto queried = GetProcessTimes(parent, &created, &exited, &kernel, &user);
			const auto actualTime = (uint64_t(created.dwHighDateTime) << 32) | created.dwLowDateTime;
			const auto waited = queried && actualTime == creationTime
				? WaitForSingleObject(parent, 30000)
				: WAIT_FAILED;
			CloseHandle(parent);
			if (waited != WAIT_OBJECT_0) {
				return 1;
			}
		} else if (GetLastError() != ERROR_INVALID_PARAMETER) {
			return 1;
		}
		for (auto j = i; j + 3 <= argc; ++j) {
			argv[j] = argv[j + 3];
		}
		argc -= 3;
		--i;
	}
#endif
	OPENSSL_init_crypto(OPENSSL_INIT_NO_ATEXIT, nullptr);

	const auto launcher = Core::Launcher::Create(argc, argv);
	return launcher ? launcher->exec() : 1;
}
