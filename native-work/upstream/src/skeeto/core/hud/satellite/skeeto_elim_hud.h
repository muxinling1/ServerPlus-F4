#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void ElimPaintHud();
// Paint-owned checkpoint baseline. A pause does not reset it.
void ElimCkptPaintPump();
void ElimCkptResetSample();
float LocalHorizSpeed();
void SpeedPaintHud();
void TimerPaintHud();

void RoundTimerOnStart();
void RoundTimerOnEnd();
DWORD RoundElapsedMs();

void SurfEnsureSpeedTimerFonts();
void ElimHudInvalidateSpeedTimerFonts();

bool ElimLineOn(int i);
void ElimSetLine(int i, bool on);
int ElimCountAt(int which);
void ElimFormatLine(int which, wchar_t* buf, int cap);
const wchar_t* ElimPresetName();
const wchar_t* ElimNumStyleName();
const wchar_t* ElimTankModeName();
