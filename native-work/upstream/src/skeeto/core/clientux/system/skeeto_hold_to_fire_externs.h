#pragma once
#include <Windows.h>
#include <atomic>

constexpr int kHoldSemiRateDefault = 2;

extern bool g_optClientHoldSemiFire;
extern bool g_optClientHoldSemiAac;
extern bool g_optShotgunReloadPump;
extern bool g_optShotgunReloadAuto;
extern int g_holdSemiRate;
extern int g_offHoldSemiButtons;
extern int g_offActiveWeapon;
extern int g_offInReload;
extern int g_offClip1;
extern int g_offNextPrimaryAttack;
extern int g_offNextShoveTime;
extern std::atomic<bool> g_paintGameUiVisible;
extern std::atomic_bool g_holdSemiHookAlive;
