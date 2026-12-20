#pragma once

#include <Windows.h>
#include <atomic>

extern bool g_optHazMolotov;
extern bool g_optHazBileJar;
extern bool g_optHazSpitter;
extern int g_hazHudAlign;
extern bool g_hazHudAbs;
extern int g_hazHudOffX;
extern int g_hazHudOffY;
extern int g_hazHudFont;
extern int g_hazHudScale;
extern int g_hazHudLayoutFont;
extern std::atomic_bool g_run;