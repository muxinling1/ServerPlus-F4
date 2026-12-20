#pragma once
#include <Windows.h>
#include <atomic>

extern bool g_optFireGateHud;
extern bool g_fireGateHudReload;
extern bool g_fireGateHudFire;
extern bool g_fireGateHudAbs;
extern int g_fireGateHudOffX;
extern int g_fireGateHudOffY;
extern int g_fireGateHudSize;
extern int g_fireGateHudSide;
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
void ClampFireGateHud();
