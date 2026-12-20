#pragma once
#include "settings/skeeto_clientux_settings.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "menu/shell/skeeto_menu_pages.h"
#include <Windows.h>
#include <atomic>

extern void* g_engine;
extern void* g_entlist;
extern void* g_engineSound;
extern std::atomic_bool g_run;
extern int g_offTeam;
extern int g_offLifeState;
extern int g_offZombieClass;
extern int g_offIsGhost;
extern int g_offOrigin;
extern int g_offModelIndex;
extern int g_offObserverMode;
extern unsigned long g_hudFont;

bool SkeetoFeaturesOn();
bool EngInGame();
bool MenuEnsureSurf();
void SurfEnsureHudFont();
bool HudMenuPage(int page);
bool HudLayoutPeer(bool opt, int page);
bool PtrCommitted(const void* p);
int EngLocal();
int EngPlayerForUserID(int id);
void* EntGet(int i);
bool IfaceAlive(void* iface);
bool EngEmitLocalSfxBus(const char* sample, float vol, int bus);
