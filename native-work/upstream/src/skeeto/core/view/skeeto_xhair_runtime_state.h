#pragma once

#include "bus/helpers/skeeto_engine_helpers.h"
#include "settings/skeeto_overlay_hud_settings.h"
#include "view/skeeto_xhair_style.h"
#include <Windows.h>
#include <atomic>

extern HWND g_gameHwnd;
extern DWORD g_paintTid;
extern std::atomic_bool g_run;
extern std::atomic_bool g_paintInGame;
extern std::atomic_bool g_paintLoading;
extern std::atomic_bool g_paintGameUiVisible;
extern std::atomic_bool g_hudTransitionQuiet;
extern std::atomic_bool g_xhairHideScene;
extern DWORD g_xhairHideUntil;
extern std::atomic_int g_dbgLifeState;
extern std::atomic_int g_dbgLocalTeam;
extern std::atomic_int g_dbgObsMode;
extern bool g_hudPostMissionQuiet;
extern bool g_reloadOverlaySuppressXhair;
extern bool g_reachAnimSuppress;
extern DWORD g_reachAnimHoldUntil;
extern int g_reachLogLeft;
extern int g_offViewModel;
extern int g_offTeam;
extern int g_offLifeState;
extern int g_offObserverMode;
extern int g_offAnimSequence;
extern int g_offAnimCycle;
extern void* g_engine;

void Log(const char* fmt, ...);
void CrashMark(int bc);
HWND FindGameWindow();
bool SkeetoFeaturesOn();
bool HudCustomHidden();
bool HudMenuPage(int page);
bool IdleSwapDeferEntityHud(bool preview);
bool ReloadProgressSample(bool* reloading, float* frac, float* remain);
bool SurfGetScreenSize(int* w, int* h);