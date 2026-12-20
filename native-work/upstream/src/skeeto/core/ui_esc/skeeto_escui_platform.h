#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cstdint>

struct MainUiServerRecord;
bool MainUiTryReadCurrentServer(MainUiServerRecord& out);

extern HWND g_gameHwnd;
extern bool g_optHideAllWorldHud;
extern bool g_optPauseSampling;

bool EngGameUiVisible();
const char* CmdArg(const int* cmd, int index);
bool BackgroundConsoleOpen();
bool BackgroundIsGameUiPaintHook(const void* address);
bool BackgroundLocateGameUiPaint(HMODULE module, void*** slot, uintptr_t* paint);
bool VtProtectWrite(void** slot, void* replacement, void** previous);
bool ListenAddrIsLoopback(const char* address);
const char* ListenChanAddr(void* channel);
DWORD RoundElapsedMs();

void MenuMarkDirty();
void MenuForceClose();
void MenuToggle();
void EscUiScheduleSettingsSave();
bool MainUiOpenBattleReport();

int SktCvarMenuWrite(const char* name, float value);
void SktCvarWritePinJob();
