#pragma once

// Bus-owned deps for listen_local runtime TU.
#include <Windows.h>
#include <atomic>
#include "settings/skeeto_listen_local_settings.h"

extern void* g_engine;
extern void* g_cvar;
extern char g_gameL4d2Dir[];
extern DWORD g_paintTid;
extern std::atomic_bool g_run;
extern std::atomic<bool> g_paintInGame;
extern std::atomic<bool> g_paintConnected;

extern std::atomic_bool g_listenHost;
inline bool ListenIsHost() { return g_listenHost.load(std::memory_order_relaxed); }
extern std::atomic<DWORD> g_paintLastDtMs;
extern std::atomic<DWORD> g_spawnQuietUntil;

int ConVarReadIntBounded(void* var, int lo, int hi);
void EnsureServerGameHooks();
void LocalPlaySync(const char* why);
void LocalPlayRestore(const char* why);
void LocalPlayPrecacheAllSurvivors(const char* why);