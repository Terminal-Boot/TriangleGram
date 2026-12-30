#pragma once

#include "base/const_string.h"

#define TDESKTOP_REQUESTED_ALPHA_VERSION (0ULL)

#ifdef TDESKTOP_ALLOW_CLOSED_ALPHA
#define TDESKTOP_ALPHA_VERSION TDESKTOP_REQUESTED_ALPHA_VERSION
#else
#define TDESKTOP_ALPHA_VERSION (0ULL)
#endif

constexpr auto AppId = "{49D63291-FCF1-42D2-AE5C-8B97630FBA81}"_cs;
constexpr auto AppNameOld = "TriangleGram for Windows"_cs;
constexpr auto AppName = "TriangleGram"_cs;
constexpr auto AppFile = "TriangleGram"_cs;
constexpr auto AppVersion = 7004006;
constexpr auto AppVersionStr = "7.4.6";
constexpr auto PlEngineVersionStr = "0.1.2";
constexpr auto AppBetaVersion = false;
constexpr auto AppAlphaVersion = TDESKTOP_ALPHA_VERSION;
