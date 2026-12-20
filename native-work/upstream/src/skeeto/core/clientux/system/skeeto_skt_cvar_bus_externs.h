#pragma once
#include <atomic>
#include <Windows.h>

extern std::atomic_bool g_pureSuppress;
extern bool g_uiAutoEnglish;
extern bool g_uiLanguageReady;
extern wchar_t g_botNameMenuStatus[];
extern char g_mapHudLayoutStem[];