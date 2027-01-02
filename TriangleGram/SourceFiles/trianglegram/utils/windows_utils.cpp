// Copyright @Radolyn, 2026
#ifdef Q_OS_WIN

#include "trianglegram/utils/windows_utils.h"

#include "core/launcher.h"
#include "trianglegram/ui/trianglegram_logo.h"
#include "base/platform/win/base_windows_winrt.h"
#include "platform/win/windows_app_user_model_id.h"

#include <QtCore/QDir>
#include <ShlObj_core.h>

std::wstring TaskbarShortcutArguments() {
	auto result = std::wstring();
	if (Core::Launcher::Instance().customWorkingDir()) {
		result = L"-workdir \"" + cWorkingDir().toStdWString() + L"\"";
	}
	const auto key = cDataFile().toStdWString();
	if (key != L"data") {
		if (!result.empty()) {
			result += L' ';
		}
		result += L"-key \"" + key + L"\"";
	}
	return result;
}

namespace {

void UpdateShortcutIcon(
		const std::wstring &path,
		const std::wstring &icon,
		const std::wstring &arguments,
		Platform::AppUserModelId::UniqueFileId executable) {
	auto link = base::WinRT::TryCreateInstance<IShellLink>(CLSID_ShellLink);
	if (!link) {
		return;
	}
	auto file = link.try_as<IPersistFile>();
	if (!file || FAILED(file->Load(path.c_str(), STGM_READWRITE))) {
		return;
	}
	WCHAR target[MAX_PATH] = {};
	if (link->GetPath(target, MAX_PATH, nullptr, 0) != S_OK
		|| Platform::AppUserModelId::GetUniqueFileId(target) != executable) {
		return;
	}
	WCHAR args[INFOTIPSIZE] = {};
	if (FAILED(link->GetArguments(args, INFOTIPSIZE)) || arguments != args) {
		return;
	}
	if (SUCCEEDED(link->SetIconLocation(icon.c_str(), 0))
		&& SUCCEEDED(file->Save(nullptr, TRUE))) {
		SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW, path.c_str(), nullptr);
	}
}

}

void reloadAppIconFromTaskBar() {
	const auto arguments = TaskbarShortcutArguments();
	const auto icon = QDir::toNativeSeparators(
		TriangleGramAssets::appIcoPath()).toStdWString();
	crl::async([=] {
		const auto hr = CoInitialize(nullptr);
		if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
			return;
		}
		const auto guard = gsl::finally([&] {
			if (SUCCEEDED(hr)) {
				CoUninitialize();
			}
		});

		const auto executable = Platform::AppUserModelId::MyExecutablePathId();
		if (!executable) {
			return;
		}
		const auto update = [&](const QString &path) {
			UpdateShortcutIcon(
				QDir::toNativeSeparators(path).toStdWString(),
				icon,
				arguments,
				executable);
		};
		const auto pinned = Platform::AppUserModelId::PinnedIconsPath();
		if (!pinned.isEmpty()) {
			const auto dir = QDir(pinned);
			for (const auto &name : dir.entryList({ u"*.lnk"_q }, QDir::Files)) {
				update(dir.filePath(name));
			}
		}
		const auto start = Platform::AppUserModelId::systemShortcutPath();
		if (!start.isEmpty()) {
			update(start + u"TriangleGram/TriangleGram.lnk"_q);
			update(start + u"TriangleGram for Windows/TriangleGram.lnk"_q);
			update(start + u"TriangleGram.lnk"_q);
		}
	});
}

#endif
