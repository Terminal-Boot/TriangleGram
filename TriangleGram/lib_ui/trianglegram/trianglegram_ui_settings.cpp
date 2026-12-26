// Copyright @Radolyn, 2026
#include "trianglegram_ui_settings.h"

#include "ui/style/style_core.h"

#include <algorithm>
#include <utility>

namespace TriangleGramUiSettings {

QString monoFont;
double wideMultiplier = 1.0;
bool materialSwitches = true;
int avatarCorners = kMaxAvatarCorners;
bool modernUi = true;
bool floatingComposeBar = true;
bool frostedChatBars = true;

void setMonoFont(QString newFont) {
	monoFont = std::move(newFont);
}

QString getMonoFont() {
	return monoFont;
}

void setWideMultiplier(double val) {
	wideMultiplier = val;
}

bool isWideMultiplied() {
	return abs(wideMultiplier - 1.0) > 0.01;
}

int getWideMultiplied(int width, double mult) {
	if (!isWideMultiplied()) {
		return width;
	}
	const auto res = width * (wideMultiplier * mult);
	return std::max(width, static_cast<int>(std::round(res)));
}

void setMaterialSwitches(bool val) {
	materialSwitches = val;
}

bool isMaterialSwitches() {
	return materialSwitches;
}

void setAvatarCorners(int val) {
	avatarCorners = val;
}

int getAvatarCorners() {
	return avatarCorners;
}

void setModernUi(bool val) {
	modernUi = val;
}

bool isModernUi() {
	return modernUi;
}

void setFloatingComposeBar(bool val) {
	floatingComposeBar = val;
}

bool isFloatingComposeBar() {
	return modernUi && floatingComposeBar;
}

void setFrostedChatBars(bool val) {
	frostedChatBars = val;
}

bool isFrostedChatBars() {
	return modernUi && frostedChatBars;
}

int modernBoxRadius(int fallback) {
	return modernUi ? std::max(fallback, style::ConvertScale(16)) : fallback;
}

int modernMenuRadius(int fallback) {
	return modernUi ? std::max(fallback, style::ConvertScale(14)) : fallback;
}

int modernButtonRadius(int fallback) {
	return modernUi ? std::max(fallback, style::ConvertScale(10)) : fallback;
}

}
