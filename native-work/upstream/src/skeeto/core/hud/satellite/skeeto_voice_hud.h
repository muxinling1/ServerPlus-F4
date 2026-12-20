#pragma once
// Voice HUD — true TU API (defs in skeeto_voice_hud.cpp).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void ClampVoiceHud();
void VoiceHudPaint();
void VoiceHudClear();
void VoiceHudNudgeScreen(int dx, int dy);
void VoiceHudInvalidateFont();
void VoiceHudResetPos();

void VoiceHudResetForSettingsLoad();
bool VoiceHudLoadSetting(const char* line);
