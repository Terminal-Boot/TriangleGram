#include "database.h"
#include "plengine/reputation_plugin_api.h"

#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <shared_mutex>
#include <string>

namespace {

struct InternetHandle {
	HINTERNET value = nullptr;
	~InternetHandle() { if (value) WinHttpCloseHandle(value); }
	InternetHandle(const InternetHandle&) = delete;
	InternetHandle &operator=(const InternetHandle&) = delete;
	explicit InternetHandle(HINTERNET handle) : value(handle) {}
};

struct FileHandle {
	HANDLE value = INVALID_HANDLE_VALUE;
	~FileHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
	FileHandle(const FileHandle&) = delete;
	FileHandle &operator=(const FileHandle&) = delete;
	explicit FileHandle(HANDLE handle) : value(handle) {}
};

AntiScam::Database Database;
std::shared_mutex DatabaseMutex;
std::atomic<uint64_t> Revision = 0;
std::atomic<bool> Started = false;
std::atomic<bool> Stopping = false;
HANDLE StopEvent = nullptr;
std::wstring CachePath;

std::optional<std::string> ReadCache() {
	const auto file = FileHandle(CreateFileW(CachePath.c_str(), GENERIC_READ,
		FILE_SHARE_READ, nullptr, OPEN_EXISTING,
		FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
	if (file.value == INVALID_HANDLE_VALUE) return std::nullopt;
	auto attributes = FILE_ATTRIBUTE_TAG_INFO{};
	auto size = LARGE_INTEGER{};
	if (!GetFileInformationByHandleEx(file.value, FileAttributeTagInfo,
		&attributes, sizeof(attributes)) || (attributes.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
		|| !GetFileSizeEx(file.value, &size) || size.QuadPart < 1
		|| size.QuadPart > AntiScam::MaxDatabaseBytes) return std::nullopt;
	auto contents = std::string(size_t(size.QuadPart), '\0');
	auto offset = size_t(0);
	while (offset != contents.size()) {
		DWORD count = 0;
		if (!ReadFile(file.value, contents.data() + offset,
			DWORD(std::min<size_t>(65536, contents.size() - offset)), &count, nullptr)
			|| !count) return std::nullopt;
		offset += count;
	}
	return contents;
}

bool SaveCache(const std::string &contents) {
	const auto temporary = CachePath + L".new-" + std::to_wstring(GetCurrentProcessId());
	bool complete = false;
	{
		const auto file = FileHandle(CreateFileW(temporary.c_str(), GENERIC_WRITE,
			0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, nullptr));
		if (file.value == INVALID_HANDLE_VALUE) return false;
		DWORD written = 0;
		complete = WriteFile(file.value, contents.data(), DWORD(contents.size()), &written, nullptr)
			&& written == contents.size() && FlushFileBuffers(file.value);
	}
	if (!complete) {
		DeleteFileW(temporary.c_str());
		return false;
	}
	const auto saved = MoveFileExW(temporary.c_str(), CachePath.c_str(),
		MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
	if (!saved) DeleteFileW(temporary.c_str());
	return saved != FALSE;
}

std::optional<std::string> DownloadDatabase() {
	const auto session = InternetHandle(WinHttpOpen(L"TriangleGram-AntiScam/1.0",
		WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
		WINHTTP_NO_PROXY_BYPASS, 0));
	if (!session.value || !WinHttpSetTimeouts(session.value, 5000, 5000, 5000, 10000)) {
		return std::nullopt;
	}
	const auto connection = InternetHandle(WinHttpConnect(session.value,
		L"raw.githubusercontent.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
	if (!connection.value) return std::nullopt;
	const auto request = InternetHandle(WinHttpOpenRequest(connection.value, L"GET",
		L"/binbash-0/AntiScam-Plugin/refs/heads/main/scambase.json",
		nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
	if (!request.value) return std::nullopt;
	DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
	DWORD headers = 32768;
	DWORD autologon = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;
	if (!WinHttpSetOption(request.value, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects))
		|| !WinHttpSetOption(request.value, WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE, &headers, sizeof(headers))
		|| !WinHttpSetOption(request.value, WINHTTP_OPTION_AUTOLOGON_POLICY, &autologon, sizeof(autologon))) {
		return std::nullopt;
	}
	const auto started = GetTickCount64();
	if (Stopping.load() || !WinHttpSendRequest(request.value,
		WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
		|| !WinHttpReceiveResponse(request.value, nullptr)) return std::nullopt;
	DWORD status = 0;
	DWORD statusSize = sizeof(status);
	if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
		WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)
		|| status != 200) return std::nullopt;
	auto contents = std::string();
	char buffer[32768];
	while (!Stopping.load() && GetTickCount64() - started < 45000) {
		DWORD received = 0;
		if (!WinHttpReadData(request.value, buffer, sizeof(buffer), &received)) return std::nullopt;
		if (!received) return contents;
		if (received > AntiScam::MaxDatabaseBytes - contents.size()) return std::nullopt;
		contents.append(buffer, received);
	}
	return std::nullopt;
}

bool InstallDatabase(const std::string &contents) {
	auto parsed = AntiScam::ParseDatabase(contents);
	if (!parsed || Stopping.load()) return false;
	{
		const auto lock = std::unique_lock(DatabaseMutex);
		Database = std::move(*parsed);
	}
	Revision.fetch_add(1, std::memory_order_release);
	return true;
}

DWORD WINAPI Run(void*) {
	try {
		if (const auto cached = ReadCache()) InstallDatabase(*cached);
		while (!Stopping.load()) {
			bool updated = false;
			try {
				if (const auto contents = DownloadDatabase()) {
					updated = InstallDatabase(*contents);
					if (updated) SaveCache(*contents);
				}
			} catch (const std::exception&) {
			}
			if (WaitForSingleObject(StopEvent, updated ? 3600000 : 300000) != WAIT_TIMEOUT) break;
		}
	} catch (const std::exception&) {
	}
	return 0;
}

int TG_REPUTATION_CALL Start(const wchar_t *cachePath) noexcept {
	try {
		if (!cachePath || !cachePath[0] || Started.exchange(true)) return 0;
		CachePath = cachePath;
		StopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (!StopEvent) return 0;
		const auto thread = CreateThread(nullptr, 0, Run, nullptr, 0, nullptr);
		if (!thread) {
			CloseHandle(StopEvent);
			StopEvent = nullptr;
			return 0;
		}
		CloseHandle(thread);
		return 1;
	} catch (const std::exception&) {
		return 0;
	}
}

void TG_REPUTATION_CALL Stop() noexcept {
	Stopping.store(true);
	if (StopEvent) SetEvent(StopEvent);
}

uint64_t TG_REPUTATION_CALL CurrentRevision() noexcept {
	return Revision.load(std::memory_order_acquire);
}

int TG_REPUTATION_CALL Lookup(
		uint64_t peerId, uint32_t peerKind, TriangleGramReputationEntryV1 *entry) noexcept {
	try {
		if (!entry || entry->size != sizeof(*entry) || Stopping.load()
			|| peerKind < TG_REPUTATION_USER || peerKind > TG_REPUTATION_CHANNEL) return 0;
		entry->evidence[0] = '\0';
		const auto lock = std::shared_lock(DatabaseMutex);
		const auto i = Database.find(peerId);
		if (i == Database.end()) return 0;
		std::memcpy(entry->evidence, i->second.c_str(), i->second.size() + 1);
		return 1;
	} catch (const std::exception&) {
		return 0;
	}
}

const TriangleGramReputationPluginV1 Plugin = {
	sizeof(TriangleGramReputationPluginV1), TG_REPUTATION_API_VERSION,
	"antiscam", "AntiScam", "Local warnings from the AntiScam public database by @binbash_0.",
	Start, Stop, CurrentRevision, Lookup,
};

}

extern "C" __declspec(dllexport) const TriangleGramReputationPluginV1 *
TG_REPUTATION_CALL trianglegramReputationPluginV1() noexcept {
	return &Plugin;
}
