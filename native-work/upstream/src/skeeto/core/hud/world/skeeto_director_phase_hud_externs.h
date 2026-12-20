#pragma once
#include <Windows.h>
#include <atomic>

extern bool g_optDirectorPhaseHud;
extern bool g_dirPhaseHudAbs;
extern int g_dirPhaseHudAlign;
extern int g_dirPhaseHudOffX;
extern int g_dirPhaseHudOffY;
extern int g_dirPhaseHudFont;
extern int g_dirPhaseHudScale;
extern int g_dirPhaseHudMode;
extern unsigned long g_dirPhaseFontId;
extern int g_dirPhaseFontTall;
extern void* g_engine;
extern std::atomic_bool g_run;

bool SkeetoFeaturesOn();
uintptr_t FindPat(const char* module, const char* pattern);
