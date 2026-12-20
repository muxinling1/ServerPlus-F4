#pragma once
// Tongue-cut trainer HUD — true TU API (defs in skeeto_tongue_cut.cpp).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void TongueCutSettingsResetDefaults();
void TongueCutHudClear();
void TongueCutHudDropResult();
void TongueCutHudPaint();
void TongueCutHudOnPullStopped(void* ev);
void TongueCutHudOnGrab(void* ev);
void ClampTongueCutHud();
void TongueCutHudResetPos();
