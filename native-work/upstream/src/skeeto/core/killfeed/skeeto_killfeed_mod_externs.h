#pragma once
#include <Windows.h>

extern bool g_optKillFeed;
extern int g_optKillFeedStyle;
extern bool g_killFeedAbs;
extern int g_killFeedAlign;
extern int g_killFeedOffX;
extern int g_killFeedOffY;
extern int g_killFeedScale;
extern int g_killFeedSiLang;
extern int g_killFeedSide;
extern int g_killFeedIconStyle;
extern bool g_killFeedCs2ModIcons;
extern bool g_killFeedIconModeLoaded;

bool CvarWriteValue(const char* name, const char* value);
bool HudCustomHidden();
bool VictimWasAirborne(int ve, bool jockey);
bool VictimWasAirborne(int ve, bool jockey, bool useLocalHit);
