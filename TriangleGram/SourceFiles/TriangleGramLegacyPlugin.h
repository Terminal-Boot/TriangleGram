#pragma once
#include <history\history.h>
#include <trianglegram/ui/settings/trianglegram_builder.h>
#include <settings/settings_builder.h>
#include <plengine/settings/settings_plugins.h>
#include <plengine/helpers/PseudoPopup.h>
#include <history\view\history_view_context_menu.h>
#include <ui\widgets\popup_menu.h>
#include <cstdint>

#ifdef TRIANGLEGRAM_LEGACY_PLUGIN
#define EXTERN_DLL_EXPORT extern "C" __declspec(dllexport)
#endif


// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.

typedef void (*ExAddToQueue)(const std::function<void()> &func);

struct MemData
{
	uintptr_t applicationAddr;
	uintptr_t activeUserPtr;
	uintptr_t activeSessionPtr;
	ExAddToQueue addToQueue;
};

struct TriangleGramLegacyPlugin
{
	wchar_t name[128];
	wchar_t description[255];
	wchar_t moduleName[128];
	MemData memData;
};

enum FilteredState
{
	NoMatch,
	Filtered,
	RejectFurtherFiltering
};

typedef void (*InternalSetup)(void);
typedef void (*InternalLoop)(void);
typedef FilteredState (*InternalDoFilterHistoryItem)(HistoryItem *);
typedef bool (*InternalExcludeDeletion)(HistoryItem *);
typedef void (*InternalDoPreProcessMessage)(std::string *in, std::string* out);
typedef void (*InternalLegacyDoPreProcessMessage)(char* in, char* out);
typedef void (*InternalDrawPopupItem)(Ui::PseudoPopup* popupMenu, HistoryItem* i);
typedef void (*InternalDrawGUI)(Settings::Builder::SectionBuilder& builder, Settings::TriangleGramBuilder::TriangleGramSectionBuilder& sectionExtras, Settings::PLEPlugins* ple);
typedef bool (*InternalIsOnline)(void);
typedef TriangleGramLegacyPlugin *(*InternalPluginInfo)();
