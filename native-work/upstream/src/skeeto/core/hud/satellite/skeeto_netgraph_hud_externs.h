#pragma once
#include <Windows.h>
#include <atomic>

extern bool g_optNetGraphHud;
extern bool g_netGraphHudTexture;
extern int g_netGraphHudDetail;
extern bool g_netGraphHudAbs;
extern int g_netGraphHudAlign;
extern int g_netGraphHudOffX;
extern int g_netGraphHudOffY;
extern int g_netGraphHudFont;
extern int g_netGraphHudScale;
extern int g_netGraphHudLayoutFont;
extern void* g_engine;
extern std::atomic_bool g_run;
extern bool g_netGraphHudHaveNet;
extern float g_netGraphHudLerpMs;
extern float g_netGraphHudPingMs;
extern DWORD g_netGraphHudSampleAt;

bool SkeetoFeaturesOn();
