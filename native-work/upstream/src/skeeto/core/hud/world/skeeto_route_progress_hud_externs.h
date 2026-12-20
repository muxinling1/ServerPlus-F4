#pragma once
#include <Windows.h>
#include <atomic>

extern bool g_optRouteProgressHud;
extern int g_routeProgressMode;
extern bool g_routeProgressAbs;
extern int g_routeProgressX;
extern int g_routeProgressY;
extern std::atomic_bool g_uiEnglish;

bool SkeetoFeaturesOn();
