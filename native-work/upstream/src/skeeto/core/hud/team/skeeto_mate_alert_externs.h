#pragma once
#include <Windows.h>
#include <atomic>
#include "hud/team/skeeto_mate_alert.h"

extern bool g_optMateLastLife;
extern bool g_optMateSave;
extern bool g_optMateLowHp;
extern bool g_mateAlertTexture[3];
extern MatePlace g_matePlace[3];
extern const int kMateDefY[3];
extern void* g_engine;
extern std::atomic_bool g_run;

void KillFeedCopyUtf8(wchar_t* dst, int cap, const char* utf8);
bool SkeetoFeaturesOn();
