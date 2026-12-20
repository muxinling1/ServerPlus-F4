#pragma once

#include <Windows.h>
#include <atomic>
#include <cstdint>

void MainUiShortcutRequest(int which);
void MainUiSetEnabled(bool on);
void MainUiUseNative();
void MainUiSettingsChanged();

extern bool g_optMainMenuUi;
extern std::atomic_bool g_mainUiMenuContext;
extern unsigned int g_mainUiHome;
extern bool g_mainUiOwned;
extern bool g_mainUiNative;
extern bool g_mainUiModal;
extern bool g_mainUiFault;
extern char g_mainUiModalName[64];
extern char g_mainUiModalClass[64];
extern bool g_mainUiModalKeyboard;
extern bool g_mainUiModalMouse;
extern int g_mainUiModalChildren;
extern int g_mainUiPopupTotal;
extern int g_mainUiPopupChecked;
extern const char* g_mainUiGate;
extern const char* g_mainUiLastGate;
extern unsigned g_mainUiPaintCount;
extern unsigned g_mainUiHideCount;
extern unsigned g_mainUiDrawCount;
extern int g_mainUiPaintMode;
extern int g_mainUiSearchVisited;
extern int g_mainUiSearchHits;
extern bool g_mainUiConnected;
extern bool g_mainUiInGame;
extern bool g_mainUiLoading;
extern unsigned int g_mainUiSearchRoot;
extern int g_mainUiPanel;
extern int g_mainUiFlyout;
extern char g_mainUiLastCommand[64];
extern int g_mainUiNotice;
extern std::atomic_bool g_mainUiUnderlay;
extern bool g_backgroundGameUiHooked;
extern int g_mainUiBackdrop;
extern int g_mainUiAddonsState;
extern DWORD g_mainUiAddonsReadAt;
extern bool g_optBackgroundEngine;
extern bool g_backgroundWasMenuActive;
extern std::atomic_int g_mainUiRequest;
extern std::atomic_bool g_mainUiBackgroundOnly;
extern int g_mainUiBackdropRgb;
extern unsigned int g_mainUiParent;
extern uint32_t g_mainUiIdentity;
extern DWORD g_mainUiSearchAt;
extern DWORD g_mainUiPopupAt;