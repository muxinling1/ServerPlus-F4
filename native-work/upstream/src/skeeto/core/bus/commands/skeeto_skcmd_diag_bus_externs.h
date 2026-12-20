#pragma once
#include <Windows.h>
#include <atomic>
#include "clientux/system/skeeto_throw_land_externs.h"

int CmdArgC(const int* cmd);
const char* CmdArg(const int* cmd, int i);
void ConEcho(const char* s);

extern std::atomic<DWORD> g_renderProbeUntil;
extern LONGLONG g_renderProbeQpcFreq;
extern unsigned int g_renderProbeFrames;
extern unsigned int g_renderProbeSlowFrames;
extern unsigned long long g_renderProbeMaxTotalUs;
extern unsigned long long g_renderProbeMaxOrigUs;
extern unsigned long long g_renderProbeMaxSkeetoUs;
extern std::atomic_bool g_paintInGame;
extern std::atomic_bool g_paintLoading;
extern bool g_hudPostMissionQuiet;
extern std::atomic_bool g_mapEnterGameThreadResetPending;
extern std::atomic_bool g_mapEnterCvarReapplyPending;
extern std::atomic<DWORD> g_paintLastDtMs;
extern int g_hudMatN;
extern int g_hudMatCreateTotal;
extern unsigned g_surfTextureDrawFaults;
extern unsigned g_surfTextureQueryFaults;
extern unsigned g_surfTextureCreateFaults;
extern int g_hudMatInvalidations;
extern unsigned g_texXhairInvalidations;
extern DWORD g_overlayClearAt;
extern std::atomic_uint32_t g_clientUiWaitFaults;
extern std::atomic_bool g_holdSemiHookAlive;
extern int g_handleLookupState;

DWORD OverlayUiLastShutdownWait();