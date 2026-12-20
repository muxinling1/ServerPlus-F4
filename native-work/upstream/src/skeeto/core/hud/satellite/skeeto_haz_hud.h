#pragma once

#include <Windows.h>

void HazHudPaint();
void HazHudResetPos();
void HazHudClearZones();
void HazHudClearKind(int kind);
void HazHudInvalidateFont();
void HazHudOnThrow(int kind, const float* land, float flightSec);
bool HazHudThrowNotifyWanted();
void ClampHazHud();
void HazHudNudgeScreen(int dx, int dy);
