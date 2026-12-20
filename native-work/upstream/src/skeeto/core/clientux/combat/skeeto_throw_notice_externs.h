#pragma once

#include <atomic>

extern void* g_engine;
extern void* g_surf;
extern bool g_menuVisible;
extern bool g_menuParked;
extern bool g_optThrowNoticeHud;
extern int g_menuPage;
extern std::atomic_bool g_run;
extern std::atomic<bool> g_paintInGame;
extern std::atomic<bool> g_paintLoading;
extern bool g_hudPostMissionQuiet;

bool SkeetoFeaturesOn();