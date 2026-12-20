#pragma once
#include "clientux/system/skeeto_sound_volume_defs.h"
#include <Windows.h>
#include <atomic>

constexpr int kAudioMixerConVarCount = 21;
extern void* g_audioMixerVars[kAudioMixerConVarCount];
extern DWORD g_audioMixerSyncAt;

extern int g_optSfxVol;
extern bool g_optClientSoundVolume;
extern bool g_optClientIdleFlashlight;
extern bool g_optGunFeel;
extern bool g_optForceMenuBind;
extern int g_menuPage;
extern bool g_menuVisible;
extern bool g_menuParked;
extern void* g_engineSound;
extern void* g_baseClient;
extern void* g_engine;
extern std::atomic_bool g_run;
extern std::atomic_bool g_paintConnected;
extern std::atomic_bool g_soundStartHooked;
extern std::atomic_bool g_engineSoundInternalHooked;
// Conservative engine EmitSound VMT fallback (non-atomic, Paint thread only).
extern bool g_engineSoundHooked;
extern DWORD g_paintTid;
extern std::atomic<DWORD> g_menuBracketPendingAt;

bool VtProtectWrite(void** slot, void* neu, void** prevOut);
bool SafeMusicHookWanted();
bool SafeMusicReplaceStockSample(const char* name);
int ConVarReadIntBounded(void* var, int lo, int hi);
void BackgroundSyncVolumeFromConVar();
int* SafeMusicVolumePtr();
int* LastMusicVolumePtr();
void Log(const char* fmt, ...);
bool IsExec(void* p);
bool IsFlashlightSample(const char* sample);
