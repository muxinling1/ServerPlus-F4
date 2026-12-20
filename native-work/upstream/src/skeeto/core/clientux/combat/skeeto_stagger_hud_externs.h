#pragma once
#include <Windows.h>
#include <atomic>

extern bool g_optStaggerHud;
extern int g_staggerHudStyle;
extern bool g_menuVisible;
extern bool g_menuParked;
extern void* g_engine;
extern void* g_surf;
extern int g_hudFontTall;
extern int g_offTeam;
extern int g_offZombieClass;
extern int g_offOrigin;
extern int g_offViewOffset;
extern int g_offAnimSequence;
extern int g_offAnimCycle;
extern int g_offStaggerTimer;
extern std::atomic_bool g_run;
