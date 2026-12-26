// Copyright @Radolyn, 2026
#pragma once

namespace TriangleGramUiSettings {

inline constexpr int kMaxAvatarCorners = 23;

void setMonoFont(QString newFont);
QString getMonoFont();

void setWideMultiplier(double val);

bool isWideMultiplied();
int getWideMultiplied(int width, double mult);

void setMaterialSwitches(bool val);
bool isMaterialSwitches();

void setAvatarCorners(int val);
int getAvatarCorners();

void setModernUi(bool val);
bool isModernUi();

void setFloatingComposeBar(bool val);
bool isFloatingComposeBar();

void setFrostedChatBars(bool val);
bool isFrostedChatBars();

int modernBoxRadius(int fallback);
int modernMenuRadius(int fallback);
int modernButtonRadius(int fallback);

}
