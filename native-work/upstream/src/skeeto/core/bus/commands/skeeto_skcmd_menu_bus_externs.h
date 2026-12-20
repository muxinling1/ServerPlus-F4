#pragma once
#include <Windows.h>
#include <atomic>
#include <cstdint>

void MenuToggle();
extern std::atomic<DWORD> g_menuBracketPendingAt;
extern DWORD g_menuIgnoreOpenUntil;
extern DWORD g_menuCmdStamp;
