#pragma once
// Bus-owned symbols consumed by skeeto_tps_aim.cpp.
#include <Windows.h>
#include <atomic>

extern void* g_engine;
extern void* g_entlist;
extern void* g_trace;
extern void* g_cvar;
extern std::atomic<bool> g_run;
extern DWORD g_paintTid;
extern std::atomic<bool> g_mapEnterGameThreadResetPending;
extern std::atomic_bool g_hudTransitionQuiet;
extern bool g_hudPostMissionQuiet;
extern bool g_idleViewArmed;
extern bool g_idleViewCapturePending;
extern std::atomic_bool g_xhairHideScene;

extern int g_offTeam;
extern int g_offLifeState;
extern int g_offOrigin;
extern int g_offViewOffset;
extern int g_offObserverMode;
extern int g_offTongueOwner;
extern int g_offPounceAttacker;
extern int g_offJockeyAttacker;
extern int g_offCarryAttacker;
extern int g_offPummelAttacker;
extern int g_offHanging;
extern int g_offIsIncapacitated;
extern int g_offTpsMountedGun;
extern int g_offTpsMountedWeapon;
extern int g_offTpsMoveType;
extern int g_offTpsWaterLevel;


bool SkeetoFeaturesOn();
bool EngGameUiVisible();
bool EngInGame();
bool EngDrawingLoading();
void Log(const char* fmt, ...);
void ConEcho(const char* msg);
const char* CmdArg(const int* cmd, int i);
int CmdArgC(const int* cmd);
void* CvarFind(const char* name);
int ConVarReadIntBounded(void* cvar, int lo, int hi);
void MenuMarkDirty();
void SurfDrawHudXhair();
bool SkeetoXhairSuppressed();
