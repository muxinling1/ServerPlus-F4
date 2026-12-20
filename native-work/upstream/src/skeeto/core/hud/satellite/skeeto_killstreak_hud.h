#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void KillStreakHudPaint();
void KillStreakHudClear();
void KillStreakHudResetPos();
void KillStreakSettingsResetDefaults();
void KillStreakHudNudgeScreen(int dx, int dy);
void KillStreakHudOnSpecialDeath(const char* victimName);
void KillStreakHudInvalidateFont();
bool KillStreakSoundPick(bool advance);
const char* KillStreakSoundDisplayName();
void CycleKillStreakWindow();
void CycleKillStreakHudStyle();
int KillStreakHudStyle();
