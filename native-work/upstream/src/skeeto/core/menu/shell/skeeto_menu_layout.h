#pragma once
// Menu design-space layout helpers (Phase F wave 3). State lives in client_runtime.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

constexpr int kMenuDesignW = 600;
constexpr int kMenuDesignH = 720; // scale reference only (not always the drawn height)
constexpr int kMenuMargin = 12;

extern float g_menuScale;
extern int g_menuOx;
extern int g_menuOy;
extern int g_menuFrameDesignW;
extern int g_menuFrameDesignH;
extern int g_menuClientCw;
extern int g_menuClientCh;
extern int g_menuContentBottom;
extern int g_menuContentRight;
extern int g_menuW;
extern int g_menuH;
extern bool g_menuLayoutDry;
extern unsigned long g_menuFont;
extern int g_menuFontTall;
extern int g_uiFont;
extern int g_uiOutline;

int MenuSx(int x);
int MenuSy(int y);
int MenuDesignLineH();
int MenuHintGap();
int MenuFooterReserve();
int MenuFrameDesignW();
void MenuNoteBottom(int designY);
void MenuNoteTextDesign(int designX, const wchar_t* text);
int MenuTextDesignW(const wchar_t* text);
void MenuCommitWidthFromContent();
void MenuPlacePanelXY();