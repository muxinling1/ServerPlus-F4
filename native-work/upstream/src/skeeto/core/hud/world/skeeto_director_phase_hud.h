#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void ClampDirectorPhaseHud();
void DirectorPhaseHudResetPos();
void DirectorPhaseHudNudgeScreen(int dx, int dy);
void DirectorPhaseHudPaint();
void DirectorPhaseHudReset();
void DirectorPhaseSettingsResetDefaults();
void DirectorPhaseHudInvalidateFont();
bool DirectorPhaseHudFlashActive();
bool DirectorTempoRead(int* outTempo);
