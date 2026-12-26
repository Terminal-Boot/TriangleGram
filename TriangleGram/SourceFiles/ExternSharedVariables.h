#pragma once

// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.

#include <vector>
#include <TriangleGramLegacyPlugin.h>

struct TrustedUAs
{
	std::vector<std::string> runtime;
	std::vector<std::string> session;
	std::vector<std::string> events;
};

struct PluginData {
	std::string name;
	std::string description;
	std::string modulePath;
	bool usesHooks = false;
	std::string hooksList;
	InternalDrawGUI drawGUI = nullptr;
	InternalDrawPopupItem drawPopupItem = nullptr;
};

inline extern std::vector<InternalDoFilterHistoryItem> FunctionsOnFilter{};
inline extern std::vector<InternalDoPreProcessMessage> FunctionsOnPrepare{};
inline extern std::vector<InternalLegacyDoPreProcessMessage> FunctionsOnPrepare_Legacy{};
inline extern std::vector<InternalIsOnline> FunctionsOnIsOnline{};
inline extern std::vector<InternalExcludeDeletion> FunctionsExcludeDeleted{};
inline extern std::vector<InternalDrawGUI> FunctionsDrawGUI{};
inline extern std::vector<InternalDrawPopupItem> FunctionsDrawPopup{};
inline extern std::vector<PluginData> pluginsData{};
inline extern TrustedUAs trusted{};