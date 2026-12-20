#pragma once
#include <Windows.h>
#include <atomic>

extern bool g_optVoiceHud;
extern bool g_voiceHudAbs;
extern int g_voiceHudAlign;
extern int g_voiceHudOffX;
extern int g_voiceHudOffY;
extern int g_voiceHudFont;
extern int g_voiceHudScale;
extern int g_voiceHudLayoutFont;
extern unsigned long g_voiceHudFontId;
extern int g_voiceHudFontTall;
extern void* g_engine;
extern std::atomic_bool g_run;

bool SkeetoFeaturesOn();
uintptr_t FindPat(const char* module, const char* pattern);
