#pragma once
// Cross-TU bridge for satellite modules.
// Engine/Surf helpers: skeeto_engine_helpers.h / skeeto_surf_helpers.h
// Feature options: each module's *_externs.h — do not pile business g_opt* here.
// HUD tex-xhair list: skeeto_tex_xhair_externs.h (defs in skeeto_surf_helpers.cpp).
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "menu/shell/skeeto_menu_layout.h"

extern bool g_menuVisible;
extern bool g_menuParked;
extern int g_menuPage;
extern int g_menuSub;
extern int g_menuPagePrev;
extern bool g_optPluginPlatform;
extern bool g_optHideAllWorldHud;
extern bool g_optPauseSampling;
extern std::atomic_bool g_mapEnterGameThreadResetPending;
extern std::atomic<int> g_dbgLifeState;
extern std::atomic<DWORD> g_spawnQuietUntil;
extern std::atomic<DWORD> g_renderProbeUntil;
extern LONGLONG g_renderProbeQpcFreq;
extern int g_handleLookupState;
extern int g_offThrowCollisionGroup;
extern int g_offAbsVelocity;
extern std::atomic<DWORD> g_paintLastDtMs;

void MenuMarkDirty();
void SaveSettings();
void MenuForceClose();
void MenuToggle();
bool HudMenuPage(int page);
bool HudLayoutSubPage();
bool HudWantsDraw(bool opt, int page);
bool HudLayoutPeer(bool opt, int page);
bool HudCustomHidden();
extern int g_uiFont;
extern int g_menuFontFlags;
extern unsigned long g_hudFont;
extern int g_hudFontTall;
extern int g_sktFontEpoch;
extern int g_offAnimCycle;
extern int g_offAnimSequence;

int ClampAdd(int v, int d, int lo, int hi);

void AudioMixerPushConVars();
bool VictimWasAirborne(int ve, bool jockey);
float ClampScale(float value);
bool HazHudThrowNotifyWanted();
void HazHudOnThrow(int kind, const float* land, float flightSec);
bool IdleSwapHudQuietActive();
int MenuDesignLineH();
int MenuDiscoveryPageCount(int page);
int MenuFooterReserve();
int MenuTextDesignW(const wchar_t* text);
int MenuHintGap();
bool DebugLogWanted();
DWORD WINAPI MainThread(LPVOID);
constexpr int MenuPageCountForItems(int itemCount);
bool VtProtectWrite(void** slot, void* neu, void** prevOut);
