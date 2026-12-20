#pragma once
// Symbols still owned by the bus. Included only by the bus and skeeto_ui_reload.cpp.
#include <Windows.h>

bool CmdLineHasFlag(const char* flag);
HWND FindGameWindow();
extern HWND g_gameHwnd;
void ElimInvalidateFont();
void MenuShellInvalidateFont();

extern unsigned long g_dirPhaseFontId;
extern unsigned long g_hudFont;
extern unsigned long g_hudSubFont;
extern unsigned long g_menuFont;
extern int g_menuFontTall;
extern unsigned long g_teamFont;
extern unsigned long g_teamFontSm;
extern unsigned long g_teamFontLg;
extern unsigned long g_dirFont;
extern unsigned long g_teamWorldNamesFont;
extern int g_teamWorldNamesFontPx;
extern unsigned long g_teamWorldFont;
extern HFONT g_menuGdiFont;
extern int g_menuGdiFontTall;
extern int g_texXhairId;
extern char g_texXhairBound[80];
extern int g_texXhairW;
extern int g_texXhairH;
extern int g_texXhairProbeMisses;
extern DWORD g_texXhairProbeAt;
extern bool g_sktUiReloadRequest;
extern bool g_sktUiVideoRequest;
