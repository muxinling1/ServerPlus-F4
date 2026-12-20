#pragma once

#include <atomic>

extern void* g_engine;
extern void* g_surf;
extern bool g_menuVisible;
extern bool g_menuParked;
extern std::atomic_bool g_run;
extern unsigned long g_hudFont;
extern int g_hudFontTall;
extern int g_offOrigin;
extern int g_offViewOffset;
extern int g_offZombieClass;
extern int g_offTeam;
extern bool g_optClientInfectedHp;
extern int g_hpTrackEnt;
extern DWORD g_hpTrackUntil;
extern bool g_optClientDmgNum;
extern bool g_optWorldFriendlyFireDmgNum;

bool SkeetoFeaturesOn();
bool EngInGame();
bool MenuEnsureSurf();
bool LocalPlayWorldToScreen(const float* world, float* sx, float* sy, int sw, int sh);
float LocalPlayHeadLift(int zombieClass);
void* EntGet(int ent);
bool IsExec(void* p);
void* VGet(void* iface, int slot);