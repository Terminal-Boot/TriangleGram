// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.
#include <vector>
#include <string>
#include <json.hpp>
#include "data/data_user.h"
#include "TriangleGramLegacyPlugin.h"
#include "ExternSharedVariables.h"

namespace ns {

	struct DefaultJSONResponse
	{
		bool ok;
		std::string error;
		std::string result_json;
	};

	void to_json(nlohmann::json& j, const ns::DefaultJSONResponse& p);
	void from_json(const nlohmann::json& j, ns::DefaultJSONResponse& p);
}

enum TypeTrust
{
	runtime,
	session,
	events
};
struct SharedMemHelper
{
	uintptr_t applicationAddr;
	UserData* activeUserPtr;
	ExAddToQueue addToQueue;
	wchar_t currentAccountName[255];
	bool isSharingScreen;
	bool isEnabled;
};

void MainInject();
bool PluginAccessAllowed();
void GrantPluginAccess();
void RevokePluginAccess();
void onMainThread();
void loadKnownPlugins();
void listenHTTP();
void processDLL(std::string dll);
std::string getPLFolder();
std::string uintToJSON(uintptr_t addr);
void loadMem();
void updIsOnline();
void openPluginsFolder();
