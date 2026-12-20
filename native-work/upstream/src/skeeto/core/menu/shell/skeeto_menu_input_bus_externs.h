#pragma once
// Symbols still owned by the bus. Included only by the bus and the menu input TU.
#include <Windows.h>
#include <atomic>

extern int g_menuW;
extern int g_menuH;
extern HMODULE g_self;
extern HWND g_gameHwnd;
extern HFONT g_menuGdiFont;
extern int g_menuGdiFontTall;
extern int g_menuGdiR;
extern int g_menuGdiG;
extern int g_menuGdiB;
extern bool g_menuPaintDirty;
extern DWORD g_menuLastDrawAt;
extern std::atomic<bool> g_paintGameUiVisible;
extern std::atomic<DWORD> g_menuBracketPendingAt;
extern DWORD g_menuIgnoreOpenUntil;
extern DWORD g_menuCmdStamp;

int UiBgA();
void MenuUpdateScale();
int MenuPageSubCount(int page);
void MenuSubSync();
void ElimInvalidateFont();
HWND FindGameWindow();
void ElimNudgeScreen(int dx, int dy);
void SpeedNudgeScreen(int dx, int dy);
void TimerNudgeScreen(int dx, int dy);
void AdrenHudNudgeScreen(int dx, int dy);
void ShoveHudNudgeScreen(int dx, int dy);
void FireGateHudNudgeScreen(int dx, int dy);
void DirHudNudgeScreen(int dx, int dy);
