#pragma once

#include <Windows.h>

bool MenuDiscoveryOwnsFocus(HWND foreground);

constexpr int kUiBgCount = 6;
constexpr int kUiTextCount = 5;
constexpr int kUiTitleCount = 5;

extern int g_uiLang;
extern bool g_optSound;
extern bool g_optDebugLog;
extern int g_optSfxVol;
extern bool g_optIcon;

extern int g_uiSizePct;
extern int g_uiAlignX;
extern int g_uiAlignY;
extern int g_uiBgAlpha;
extern int g_uiBg;
extern int g_uiText;
extern int g_uiTitle;
extern int g_uiFont; // defined in menu_shell_settings.cpp
extern int g_uiOutline;

extern bool g_menuDefaultBindDone;
extern bool g_optForceMenuBind;
extern bool g_optKbListSection;
extern bool g_optPluginPlatform;

void MenuShellClampStyle();
void MenuShellClampSfxVol();