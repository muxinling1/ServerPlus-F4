#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

extern bool g_routeProgressSound;
void RouteProgressSettingsResetDefaults();
void RouteProgressHudPaint();
