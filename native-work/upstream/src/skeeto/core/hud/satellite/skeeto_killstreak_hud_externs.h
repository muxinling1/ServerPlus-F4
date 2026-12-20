#pragma once
#include <Windows.h>
#include <atomic>

extern bool g_optKillStreakHud;
extern int g_killStreakWindowSec;
extern bool g_optKillStreakSound;
extern char g_killStreakSound[128];
extern int g_killStreakHudAlign;
extern bool g_killStreakHudAbs;
extern int g_killStreakHudOffX;
extern int g_killStreakHudOffY;
extern int g_killStreakCount;
extern DWORD g_killStreakLastKillAt;
extern DWORD g_killStreakShowBorn;
extern DWORD g_killStreakShowUntil;
extern DWORD g_killStreakSoundPlayAt;
extern char g_killStreakPendingSound[128];
extern unsigned long g_killStreakTitleFont;
extern unsigned long g_killStreakCountFont;
extern int g_killStreakHudScale;
extern int g_killStreakHudFontTitle;
extern int g_killStreakHudFontCount;
extern int g_killStreakHudFontTitleTall;
extern int g_killStreakHudFontCountTall;
extern void* g_engine;
extern std::atomic_bool g_run;

bool SkeetoFeaturesOn();
void PlayHitSound(const char* relativePath);
