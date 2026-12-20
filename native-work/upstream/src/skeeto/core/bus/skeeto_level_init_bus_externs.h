#pragma once
#include <Windows.h>
#include <atomic>

using LevelInitPreFn = void(__fastcall*)(void*, void*, const char*);
using ServerLevelInitFn = bool(__fastcall*)(void*, void*, const char*, const char*, const char*, const char*, bool, bool);
using ServerLevelShutdownFn = void(__fastcall*)(void*, void*);

extern LevelInitPreFn g_origLevelInitPre;
extern ServerLevelInitFn g_origServerLevelInit;
extern ServerLevelShutdownFn g_origServerLevelShutdown;
extern void* g_hookServerLevelInit;
extern void* g_hookServerLevelShutdown;
extern bool g_serverLevelHookLogged;
extern std::atomic_bool g_run;
extern std::atomic_bool g_ready;
extern std::atomic_bool g_overlayBoundaryClearPending;
extern char g_gameL4d2Dir[];

void MainUiConsumeExpertPending();
void MainUiQuickTestLoadoutLevelInit(const char* mapName);
void PurePolicyRecheck(const char* trigger);
bool SkeetoFeaturesOn();
void Log(const char* fmt, ...);
bool VtProtectWrite(void** slot, void* neu, void** prevOut);
void* GetIface(const char* module, const char* name);
bool IfaceAlive(void* iface);