#pragma once
#include "settings/skeeto_scan_outline_settings.h"
#include "clientux/scan/skeeto_clientux_scan_kinds.h"
#include <Windows.h>

extern bool g_optSupplyScanHud;
extern bool g_supplyScanHudLive;
extern int g_supplyScanHudKinds;
extern uint16_t g_supplyScanHudCount[];

bool MenuEnsureSurf();
bool HudMenuPage(int page);
bool HudLayoutPeer(bool opt, int page);
