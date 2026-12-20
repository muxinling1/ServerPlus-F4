#pragma once

#include "bus/skeeto_host.h"

constexpr int kElimLineCount = 8;
constexpr int kElimShowAll = 255;
constexpr int kElimShowCompact = 3;
constexpr int kElimShowLegacyFull = 31;
constexpr int kElimFontMin = kHudFontMin;
constexpr int kElimFontMax = kHudFontMax;

extern bool g_optSpeed;
extern bool g_optTimer;

extern int g_elimMode;
extern bool g_elimTexture;
extern int g_elimAlign;
extern bool g_elimAbs;
extern int g_elimOffX;
extern int g_elimOffY;
extern int g_elimFont;
extern int g_elimScale;
extern int g_elimLayoutFont;
extern int g_elimLang;
extern int g_elimCompact;
extern int g_elimShow;
extern int g_elimNumStyle;
extern int g_elimTankMode;

extern int g_speedAlign;
extern bool g_speedAbs;
extern int g_speedOffX;
extern int g_speedOffY;
extern int g_speedFont;
extern int g_speedScale;
extern bool g_speedTexture;
extern int g_speedLayoutFont;

extern int g_timerAlign;
extern bool g_timerAbs;
extern int g_timerOffX;
extern int g_timerOffY;
extern int g_timerFont;
extern int g_timerScale;
extern bool g_timerTexture;
extern int g_timerLayoutFont;

void ElimHudSettingsResetDefaults();
void ElimHudSettingsLoadBegin();
void ElimHudSettingsLoadEnd();
bool ElimHudSettingsNeedsSaveRewrite();

void ClampElimHud();
void ClampSpeedHud();
void ClampTimerHud();
void ElimApplyPreset(bool compact);