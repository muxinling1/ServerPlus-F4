#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void ClampClockHud();
void ClockPaintHud();
void ClockNudgeScreen(int dx, int dy);
void ClockInvalidateFont();
void ClockResetPos();
void ClockSettingsResetDefaults();
void ClockSettingsLoadBegin();
void ClockSettingsLoadEnd();

int ClockHudMenuPageCount();
bool ClockHudMenuKey(int digit);
bool ClockHudMenuAdjust(int dir);
