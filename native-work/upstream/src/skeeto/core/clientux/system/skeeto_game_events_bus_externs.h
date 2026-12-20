#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "clientux/system/skeeto_game_events_shared.h"
#include "ui_main/skeeto_mainui_services.h"
#include <Windows.h>
#include <atomic>

extern std::atomic<bool> g_ready;
extern std::atomic_bool g_run;
extern volatile LONG g_fireCalls;
extern int g_evtLogLeft;
extern int g_localUserId;
extern std::atomic<unsigned> g_campaignMapEpoch;
extern std::atomic_bool g_campaignRoundReset;
extern std::atomic<int> g_eclipseVanilla;
extern std::atomic_bool g_policyDirty;
extern bool g_optMainMenuUi;
extern bool g_optMainUiBattleArchive;

extern int g_offOriginCommon;
extern int g_offOrigin;
extern int g_deathLogLeft;
extern int g_skipLogLeft;
extern int g_meleeKillEnt;
extern DWORD g_meleeKillAt;
extern int g_meleeKillUid;

extern GameEventsCiKillUndo g_ciKillUndo;
extern ElimTankDedupSlot g_elimTankDedup[4];
extern DWORD g_elimTankUnmatchedAt[2][4];

void RefreshLocalUserId();
void Log(const char* fmt, ...);
const char* EvName(void* ev);
void CrashMark(int bc);

void HudMapEnterStableArm(const char* why);
void HudPostMissionQuietBegin(const char* why);
void XhairHideNow();

bool TabBoardEnabled();
void TabBoardOnPlayerDeath(void* ev);
void TabBoardCountKill(int uid, bool si);
void TabBoardUncountCiKill(int uid);

void HazHudClearZones();
void SilentSiOnPlayerSpawn(void* ev);
void SilentSiClear(bool suppressExisting);
void FinaleRescueHudStart(const char* eventName);
void FinaleRescueHudClear();
void FinaleRescueHudOnTankSpawn();
void FinaleRescueHudOnVehicleReady();
void TankRockNoticeOnAbilityUse(void* ev);
void TankRockNoticeOnRockKilled();
void TankRockNoticeClearUser(int userId);
void TankRockNoticeClear();
void AdrenHudOnLocalUsed();
void TankSpawnNoticeClear();
void ElimOnMissionLost();
void IdleSwapHudOnSwapEvent(const char* evName, int playerUid, int botUid);

extern void* g_events;
extern bool g_listening;
extern void* g_listenerManagerAtRegistration;

using AddListenerFn = bool(__thiscall*)(void*, void*, const char*, bool);
using RemoveListenerFn = void(__thiscall*)(void*, void*);
