#pragma once
#include <Windows.h>
#include <atomic>

extern bool g_optClock;
extern int g_clockAlign;
extern bool g_clockAbs;
extern int g_clockOffX;
extern int g_clockOffY;
extern int g_clockFont;
extern bool g_clockTexture;
extern int g_clockScale;
extern int g_clockLayoutFont;
extern void* g_engine;
extern std::atomic_bool g_run;
extern unsigned long g_hudSubFont;

bool SkeetoFeaturesOn();
void SurfEnsureHudSubFont();
