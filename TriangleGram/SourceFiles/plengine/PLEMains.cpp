// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.


#include "PLEMains.h"
#include "plengine/reputation.h"
#include "plengine/plugin_task_queue.h"
#include "plengine/plugin_preferences.h"
#include "plengine/plugin_sdk.h"
#include "plengine/plugin_settings.h"
#include "core/version.h"
#include "scheme.h"
#include <core/application.h>
#include "apiwrap.h"
#include <base/unixtime.h>
#include <Shlwapi.h>
#include "shellapi.h"
#include "plengine/helpers/MixedServer.h"
#undef small
#include "MainQueue.h"
#include <trianglegram/utils/telegram_helpers.h>
#include "main/main_session.h"
#include "api/api_updates.h"
#include <stddef.h>
#include <atomic>
#include <charconv>
#include <thread>
#include <set>
#include <QtCore/QDir>
#include <QtCore/QCoreApplication>
#include <QtCore/QThread>
#include <QtCore/QFileInfo>
#include "base/call_delayed.h"
#include "storage/storage_domain.h"
#include "main/main_domain.h"
#include "crl/crl_on_main.h"
#include "main/main_account.h"
#include "data/data_changes.h"
#include "data/data_session.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

using json = nlohmann::json;
using namespace ns;
namespace {
struct PluginRuntime {
	PLEngine::PluginTaskQueue queue;
	std::thread worker;

	void stop() {
		queue.close();
		if (worker.joinable()) worker.join();
	}
};

PluginRuntime &Runtime() {
	static const auto instance = new PluginRuntime;
	return *instance;
}

std::set<std::string> LoadedPlugins;

struct PluginLoadBatch : std::enable_shared_from_this<PluginLoadBatch> {
	std::vector<std::string> files;
	std::size_t position = 0;
	std::uint64_t generation = 0;

	void next() {
		if (!Runtime().queue.current(generation) || position == files.size()) return;
		processDLL(files[position++]);
		if (position < files.size()) {
			base::call_delayed(50, &Core::App(), [self = shared_from_this()] {
				self->next();
			});
		}
	}
};
}

bool PluginAccessAllowed() {
	return Runtime().queue.allowed();
}

void GrantPluginAccess() {
	if (!Core::App().domain().local().hasLocalPasscode()
		|| Core::App().passcodeLocked()
		|| Core::Quitting()) {
		return;
	}
	if (Runtime().queue.grant()) {
		loadKnownPlugins();
	}
}

void RevokePluginAccess() {
	Runtime().queue.revoke();
	PLEngine::RevokePluginSettings();
	PLEngine::RevokeReputationPlugins();
	PLEngine::RevokeSdkPlugins();
}

namespace ns {
	void to_json(nlohmann::json& j, const ns::DefaultJSONResponse& p) {
		j = nlohmann::json{ {"ok", p.ok}, {"error", p.error}, {"result_json", p.result_json} };
	}

	void from_json(const nlohmann::json& j, ns::DefaultJSONResponse& p) {
		j.at("ok").get_to(p.ok);
		j.at("error").get_to(p.error);
		j.at("result_json").get_to(p.result_json);
	}

}

std::atomic<int> pollingRate = 1000;

ApiWrap* activeAccWrapper;
SharedMemHelper memHelper;

std::queue<std::function<void()>>* GetQueuePtr() { return Runtime().queue.legacyQueue(); }

void AddToQueue(const std::function<void()>& func) {
	Runtime().queue.push(func);
}

std::string OKResponse(bool ok = true, std::string errors = "", std::string res = "") {
	ns::DefaultJSONResponse aok = { ok, errors, res };
	json aokj = aok;
	return aokj.dump().c_str();
}

std::string GetTrustedNameByType(TypeTrust t) {
	return std::string(t == TypeTrust::runtime ? "Remote Code Execution" : t == TypeTrust::session
		? "Sessions and accounts"
		: "Updates & Events");
}

std::string getUA(const httplib::Request& req) {
	return (req.has_header("User-Agent")
		? req.get_header_value("User-Agent")
		: (req.has_header("user-agent") ? req.get_header_value("user-agent") : "No user agent provided"));
}

bool IsTrustedUA(std::string, TypeTrust trust) {
	if (!PluginAccessAllowed()) {
		return false;
	}
	const auto message = std::string(
		"An application requests " + GetTrustedNameByType(trust) +
		". This may allow access to your Telegram account. "
		"Approve only if you initiated this request.");
	wchar_t text[2048]{};
	mbstowcs(text, message.c_str(), 2047);
	return IDOK == MessageBox(NULL, text, L"Security warning", MB_OKCANCEL)
		&& PluginAccessAllowed();
}

void updMemHelp() {
	if (PluginAccessAllowed() && Core::App().maybePrimarySession()) {
		memHelper.applicationAddr = (uintptr_t)Core::Application::Instance;
		memHelper.isSharingScreen = Core::App().isSharingScreen();
		memHelper.addToQueue = &AddToQueue;
		memHelper.activeUserPtr = Core::App().activeAccount().session().user();
		const auto name = memHelper.activeUserPtr->name().left(254).toStdWString();
		std::copy(name.begin(), name.end(), memHelper.currentAccountName);
		memHelper.currentAccountName[name.size()] = L'\0';
	}
	base::call_delayed(pollingRate.load(std::memory_order_relaxed), &Core::App(), [] {
		updMemHelp();
	});
}

void updIsOnline() {
	if (PluginAccessAllowed() && Core::App().maybePrimarySession()) {
		for (size_t i = 0; i < FunctionsOnIsOnline.size(); i++) {
			if ((bool)FunctionsOnIsOnline.at(i)() == true) {
				if (const auto controller = Core::App().activeWindow()->sessionController()) {
					controller->session()
						.updates()
						.api()
						.request(MTPaccount_UpdateStatus(MTP_bool(false)))
						.send();
				}
				break;
			}
		}
	}
	base::call_delayed(2000, &Core::App(), [] { updIsOnline(); });
}

void openPluginsFolder()
{
	const auto folder = QString::fromStdString(getPLFolder());
	QDir().mkpath(folder);
	ShellExecuteW(nullptr, L"open", reinterpret_cast<LPCWSTR>(folder.utf16()),
		nullptr, nullptr, SW_SHOWNORMAL);
}

void loadMem() {
	if (!PluginAccessAllowed()) {
		return;
	}
	if (!std::atomic_ref<bool>(memHelper.isEnabled).exchange(true)) {
		updMemHelp();
	}
}

std::string uintToJSON(uintptr_t addr) {
	json b;
	char addrv[128];
	sprintf(addrv, "%p", addr);
	b["address"] = addrv;
	return b.dump();
}

std::string getPLFolder() {
	return QDir::current().absoluteFilePath("plugins").toStdString();
}

void processDLL(std::string dll) {
	if (QThread::currentThread() != QCoreApplication::instance()->thread()) {
		const auto generation = Runtime().queue.generation();
		crl::on_main([dll = std::move(dll), generation] {
			if (Runtime().queue.current(generation)) processDLL(dll);
		});
		return;
	}
	if (!PluginAccessAllowed() || !Core::App().maybePrimarySession()) return;
	if (!PLEngine::PluginEnabled(QString::fromStdString(dll))) return;
	const auto folder = QFileInfo(QString::fromStdString(getPLFolder())).canonicalFilePath();
	const auto infoPath = QFileInfo(QDir(folder).absoluteFilePath(QString::fromStdString(dll)));
	const auto canonical = infoPath.canonicalFilePath();
	if (folder.isEmpty()
		|| !canonical.startsWith(folder + '/', Qt::CaseInsensitive)
		|| infoPath.suffix().compare("dll", Qt::CaseInsensitive) != 0
		|| !LoadedPlugins.insert(canonical.toCaseFolded().toStdString()).second) {
		return;
	}
	std::string dllPath = std::string("[" + dll + "] ");
	HINSTANCE dllInstance = LoadLibraryExW(
		reinterpret_cast<LPCWSTR>(canonical.utf16()), nullptr,
		LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);

	if (dllInstance == NULL) {
		LoadedPlugins.erase(canonical.toCaseFolded().toStdString());
		wchar_t a[512];
		std::string err = std::string("DLL ") + dll + std::string(" failed to load with code ") + std::to_string(GetLastError());
		mbstowcs(a, err.c_str(),
			512);
		std::cout << ((err + std::string("\n")).c_str());
		MessageBox(NULL, a, L"Plugin load error", MB_OK);
		return;
	}

	const auto sdkEntry = reinterpret_cast<TriangleGramGetPluginV1>(
		GetProcAddress(dllInstance, "trianglegramPluginV1"));
	if (sdkEntry) {
		auto data = PluginData();
		if (PLEngine::RegisterSdkPlugin(
				QString::fromStdString(dll),
				sdkEntry(),
				data)) {
			pluginsData.push_back(std::move(data));
		} else {
			FreeLibrary(dllInstance);
			LoadedPlugins.erase(canonical.toCaseFolded().toStdString());
		}
		return;
	}
	const auto settingsProvider = reinterpret_cast<TriangleGramGetPluginSettingsV1>(
		GetProcAddress(dllInstance, "trianglegramPluginSettingsV1"));
	if (settingsProvider && !PLEngine::RegisterPluginSettings(
			QString::fromStdString(dll), settingsProvider(), AppVersion)) {
		FreeLibrary(dllInstance);
		LoadedPlugins.erase(canonical.toCaseFolded().toStdString());
		return;
	}
	const auto reputation = reinterpret_cast<TriangleGramGetReputationPluginV1>(
		GetProcAddress(dllInstance, "trianglegramReputationPluginV1"));
	if (reputation) {
		const auto api = reputation();
		if (PLEngine::RegisterReputationPlugin(api)) {
			PluginData data;
			data.name = api->name;
			data.description = api->description;
			data.modulePath = dll;
			data.usesHooks = true;
			data.hooksList = "Local peer reputation provider\n";
			pluginsData.push_back(std::move(data));
			PLEngine::ActivatePluginSettings(QString::fromStdString(dll));
		} else {
			FreeLibrary(dllInstance);
			LoadedPlugins.erase(canonical.toCaseFolded().toStdString());
		}
		return;
	}
	const auto info = (InternalPluginInfo)GetProcAddress(dllInstance, "pluginInfo");
	if (!info && settingsProvider) {
		PLEngine::ActivatePluginSettings(QString::fromStdString(dll));
		const auto schema = PLEngine::PluginSettings(QString::fromStdString(dll));
		auto data = PluginData();
		data.name = schema.name.isEmpty() ? QFileInfo(canonical).completeBaseName().toStdString() : schema.name.toStdString();
		data.modulePath = dll;
		pluginsData.push_back(std::move(data));
		return;
	}
	TriangleGramLegacyPlugin* pl = info ? info() : nullptr;
	if (pl == NULL) {
		wchar_t a[512];
		std::string err = std::string("DLL ") + dll + std::string(" 's global structure failed to load with code  ") + std::to_string(GetLastError());
		std::cout << ((err + std::string("\n")).c_str());
		mbstowcs(
			a, err.c_str(), 512);

		MessageBox(NULL, a, L"Plugin execution error", MB_OK);
		return;
	}
	
	InternalSetup set_func = (InternalSetup)GetProcAddress(dllInstance, "internalSetup");
	InternalLoop loop_func = (InternalLoop)GetProcAddress(dllInstance, "internalLoop");
	InternalDoFilterHistoryItem func = (InternalDoFilterHistoryItem)GetProcAddress(dllInstance, "doFilterHistoryItem");
	InternalLegacyDoPreProcessMessage func2_l =
		(InternalLegacyDoPreProcessMessage)GetProcAddress(dllInstance, "doPreProcessMessage");

	InternalDoPreProcessMessage func2 = (InternalDoPreProcessMessage)GetProcAddress(dllInstance, "doPreProcessMessageStd");


	InternalIsOnline func4 = (InternalIsOnline)GetProcAddress(dllInstance, "doReturnIsOnline");
	InternalExcludeDeletion func5 = (InternalExcludeDeletion)GetProcAddress(dllInstance, "doExcludeDeleted");
	InternalDrawGUI func6 = (InternalDrawGUI)GetProcAddress(dllInstance, "doDrawGUI");
	InternalDrawPopupItem func7 = (InternalDrawPopupItem)GetProcAddress(dllInstance, "doDrawPopup");


	PluginData d;
	char _b[2048];
	wcstombs(_b, pl->name, 2048);
	char __b[2048];
	wcstombs(__b, pl->description, 2048);
	d.name = _b;
	d.description = __b;
	d.usesHooks = func2 != NULL || func != NULL || func4 != NULL|| func5 != NULL;
	d.modulePath = dll;
	d.hooksList = "";

	if (func != NULL) {
		FunctionsOnFilter.push_back(func);
		d.hooksList += "Shared filters hook (can filter out messages before shared filters) \n";
		std::cout << dllPath << ("Got shared filters function handle!\n");
	}
	if (func2 != NULL) {
		FunctionsOnPrepare.push_back(func2);
		d.hooksList += "Message preparation hook (can intercept your messages, and change them on send time) \n";
		std::cout << dllPath << ("Got message preparation function handle!\n");
	}
	if (func2_l != NULL) {
		FunctionsOnPrepare_Legacy.push_back(func2_l);
		d.hooksList += "Legacy message preparation hook (can intercept your messages, and change them on send time, has issues and may corrupt your messages) \n";
		std::cout << dllPath << ("Got message preparation function handle!\n");
	}
	if (func4 != NULL) {
		FunctionsOnIsOnline.push_back(func4);
		d.hooksList += "Online hook (can modify your online state) \n";
		std::cout << dllPath << ("Got online function handle!\n");
	}
	if (func5 != NULL) {
		FunctionsExcludeDeleted.push_back(func5);
		d.hooksList += "Exclude deletion hook (can exclude messages out of \"save deleted\") \n";
		std::cout << dllPath << ("Got InternalExcludeDeletion function handle!\n");
	}
	if (func6 != NULL) {
		FunctionsDrawGUI.push_back(func6);
		d.drawGUI = func6;
		d.hooksList += "Can draw GUI \n";
		std::cout << dllPath << ("Got DrawGUI function handle!\n");
	}
	if (func7 != NULL) {
		FunctionsDrawPopup.push_back(func7);
		d.drawPopupItem = func7;
		d.hooksList += "Can add popup items \n";
		std::cout << dllPath << ("Got Popup Item function handle!\n");
	}
	pl->memData.activeUserPtr = (uintptr_t)(UserData*)(Core::App().activeAccount().session().user());
	pl->memData.activeSessionPtr = (uintptr_t)(&Core::App().activeAccount().session());
	pl->memData.addToQueue = &AddToQueue;
	pl->memData.applicationAddr = (uintptr_t)Core::Application::Instance;
	std::cout << dllPath << ("Shared memory pointers successfully!\n");

	if (set_func != NULL) {
		d.hooksList += "Has Setup function (will run once on startup) \n";
	}
	if (loop_func != NULL) {
		d.hooksList += "Has Loop function (will run in a loop) \n";
	}
	pluginsData.push_back(d);

	if(set_func!=NULL){
		std::cout << dllPath << ("Exec-ing setup..\n");
		set_func();
	}
	PLEngine::ActivatePluginSettings(QString::fromStdString(dll));
	if (loop_func != NULL) {
		std::thread([=] {
			while (PluginAccessAllowed()) {
				loop_func();
			}
		}).detach();
	}
}


void listenHTTP() {
	MixedServer ms;

	const auto cert = qEnvironmentVariable("AYUPL_SSL_CERT").toUtf8();
	const auto key = qEnvironmentVariable("AYUPL_SSL_KEY").toUtf8();
	const auto host = qEnvironmentVariable("AYUPL_HOST").toUtf8();
	const auto port = qEnvironmentVariable("AYUPL_PORT").toLatin1();
	auto portx = int();
	const auto [end, error] = std::from_chars(port.constData(), port.constData() + port.size(), portx);
	const auto val = error == std::errc() && end == port.constData() + port.size()
		&& portx >= 1 && portx < 65535;
	if (!val || !ms.Init(host.constData(), cert.constData(), key.constData())) {
		return;
	}

	ms.Get("/api/ping",
		[](const httplib::Request&, httplib::Response& res)
		{ res.set_content(OKResponse(), "application/json"); });

	ms.Get("/api/runtime/setPolling",
		[](const httplib::Request& req, httplib::Response& res)
		{
			const auto rate = req.get_param_value("rate");
			auto parsedRate = int();
			const auto [end, error] = std::from_chars(
				rate.data(), rate.data() + rate.size(), parsedRate);
			if (error != std::errc() || end != rate.data() + rate.size()) {
				res.status = 400;
				res.set_content(OKResponse(false, "Invalid polling rate.", "null"), "application/json");
				return;
			}
			std::string ua = getUA(req);
			bool good = IsTrustedUA(ua, TypeTrust::runtime);
			res.status = good ? 200 : 403;
			if (good && std::atomic_ref<bool>(memHelper.isEnabled).load()) {
				pollingRate.store(parsedRate <= 10 ? 10 : parsedRate, std::memory_order_relaxed);
			}
			res.set_content(
				OKResponse(good,
					good ? (std::atomic_ref<bool>(memHelper.isEnabled).load() ? "" : "Nobody's updating MemHelper, though.") : "User rejected trust elevation request.",
					good ? uintToJSON((uintptr_t)&memHelper) : "null"),
				"application/json");
		});

	ms.Get("/api/runtime/load",
		[](const httplib::Request& req, httplib::Response& res)
		{
			std::string ua = getUA(req);
			bool good = IsTrustedUA(ua, TypeTrust::runtime);
			res.status = good ? 200 : 403;
			if (good) {
				std::string libName = req.get_param_value("name");
				AddToQueue([libName] {
					loadMem();
					processDLL(libName);
				});
			}
			res.set_content(OKResponse(good,
				good ? "" : "User rejected trust elevation request.",
				good ? uintToJSON((uintptr_t)&memHelper) : "null"),
				"application/json");
		});

	ms.Get("/api/runtime/export",
		[](const httplib::Request& req, httplib::Response& res)
		{
			std::string ua = getUA(req);
			bool good = IsTrustedUA(ua, TypeTrust::runtime);
			res.status = good ? 200 : 403;
			if (good) {
				AddToQueue([] { loadMem(); });
			}
			res.set_content(OKResponse(good,
				good ? "" : "User rejected trust elevation request.",
				good ? uintToJSON((uintptr_t)&memHelper) : "null"),
				"application/json");
		});

	ms.Get("/api/session/get",
		[](const httplib::Request&, httplib::Response& res)
		{
			res.status = 403;
			res.set_content(OKResponse(false, "Session export is disabled.", "null"), "application/json");
		});
	ms.Listen(val ? portx : 8080);
}



void loadKnownPlugins() {
	if (!PluginAccessAllowed()) {
		return;
	}
	if (!Core::App().maybePrimarySession()) {
		base::call_delayed(1000, &Core::App(), [] { loadKnownPlugins(); });
		return;
	}
	auto folder = QDir(QString::fromStdString(getPLFolder()));
	folder.mkpath(".");
	auto batch = std::make_shared<PluginLoadBatch>();
	batch->generation = Runtime().queue.generation();
	for (const auto &file : folder.entryList({"*.dll"}, QDir::Files | QDir::NoSymLinks)) {
		batch->files.push_back(folder.absoluteFilePath(file).toStdString());
	}
	base::call_delayed(250, &Core::App(), [batch] { batch->next(); });
	updIsOnline();
}


void onMainThread() {
	auto task = PLEngine::PluginTaskQueue::Task();
	while (Runtime().queue.waitPop(task)) {
		if (task) {
			QMetaObject::invokeMethod(QCoreApplication::instance(), std::move(task), Qt::QueuedConnection);
		}
	}
}

void MainInject() {
	if (qEnvironmentVariable("AYUPL_CONSOLE") == "1" && AllocConsole()) {
		SetConsoleTitleW(L"TriangleGram Plugin Engine");
		auto stream = static_cast<FILE*>(nullptr);
		freopen_s(&stream, "CONOUT$", "w", stdout);
		freopen_s(&stream, "CONOUT$", "w", stderr);
		freopen_s(&stream, "CONIN$", "r", stdin);
	}

	QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
		[] { Runtime().stop(); });
	QObject::connect(QCoreApplication::instance(), &QObject::destroyed,
		[] { Runtime().stop(); });
	Runtime().worker = std::thread(onMainThread);
	std::thread(listenHTTP).detach();
}
