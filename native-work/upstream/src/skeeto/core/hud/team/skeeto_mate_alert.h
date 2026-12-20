#pragma once
// Mate alert HUD — true TU API (defs in skeeto_mate_alert.cpp).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

struct MatePlace {
	bool abs;
	int align;
	int ox;
	int oy;
	int scale;
};

void ClampMateAlert();
void MateAlertPaint();
void MateAlertSettingsResetDefaults();
void MateAlertClear();
void MateAlertResetPos();
void MateAlertResetKind(int kind);
void MateAlertDropKind(int kind);
void MateAlertNudgeScreen(int kind, int dx, int dy);
void MateAlertOnRescue(int helper);
void MateAlertInvalidateFont();
