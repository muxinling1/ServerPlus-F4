#pragma once
#include <Windows.h>
#include <atomic>
extern bool g_optFinaleRescueHud;
extern void* g_engine;
extern std::atomic_bool g_run;
bool SkeetoFeaturesOn();
bool HudWantsDraw(bool opt, int page);
bool HudMenuPage(int page);
bool HudLayoutPeer(bool opt, int page);
bool MenuEnsureSurf();
bool EngInGame();
bool EngDrawingLoading();
bool IdleSwapDeferEntityHud(bool preview);
void Log(const char* fmt, ...);
