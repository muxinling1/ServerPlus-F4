#pragma once

extern bool g_optCacheOffloadHud;
extern int g_cacheHudFont;
extern int g_cacheHudScale;
extern int g_cacheHudAlign;
extern bool g_cacheHudAbs;
extern int g_cacheHudOffX;
extern int g_cacheHudOffY;

void CacheOffloadHudResetSettings();
void ClampCacheOffloadHud();
bool CacheOffloadHudWanted();
void CacheOffloadHudPaint();
void CacheOffloadHudInvalidateFont();
