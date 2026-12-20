#pragma once

#include <Windows.h>
#include <atomic>

extern std::atomic<int> g_dbgLocalEnt;
extern std::atomic<int> g_dbgLifeState;
extern std::atomic<int> g_dbgLocalTeam;
extern std::atomic<int> g_dbgObsMode;
extern std::atomic<bool> g_paintInGame;
extern std::atomic<bool> g_paintLoading;
extern std::atomic<bool> g_paintGameUiVisible;
extern std::atomic<bool> g_run;
extern bool g_menuVisible;
extern bool g_menuParked;

extern int g_hitDetectLogLeft;
extern DWORD g_localAirHitAt[65];

extern int g_offHealth;
extern int g_offTeam;
extern int g_offOrigin;
extern int g_offZombieClass;
extern int g_offLifeState;
extern int g_offViewOffset;
extern int g_offIsIncapacitated;
extern int g_offActiveWeapon;
extern int g_offCheckpointDamageToTank;
extern int g_offCheckpointDamageToWitch;
extern int g_offMaxHealth;
extern int g_offSurvivorCharacter;

extern void* g_engine;
extern void* g_entlist;
extern void* g_surf;

extern wchar_t g_hpTipLine[160];
extern DWORD g_hpTipUntil;

bool FeedbackLocalSurvivorActive();