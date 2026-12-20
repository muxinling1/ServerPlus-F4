#pragma once
// Screen fade / health cue / delayed sfx / low-ammo click — true TU
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
void ScreenFadeSettingsResetDefaults();
void ClientUxPaintScreenFade();
bool ClientUxScreenFadePending();
void ClientUxClearScreenFadeKind(int kind);
void ClientUxScreenFadeTrigger(int kind, int r, int g, int b, int alpha, DWORD durationMs);
void ClientUxResetHealthCueArms();
void ClientUxHealthCueOnIdleSwap();
void ClientUxHealthCuePaintTick();
void ClientUxOnHealFadeEvent(void* ev);
void ClientUxPumpDelayedSfx();
void ClientUxClearDelayedSfx();
void ClientUxClearDelayedSfxKind(int kind);
bool ClientUxDelayedSfxPending();
void ClientUxOnWeaponReloadClank(void* ev);
void ClientUxLowAmmoPaintTick();
void ClientUxPlayGamesound(const char* path);
void ClientUxPlayGamesoundUnthrottled(const char* path, float vol = -1.f);
void ClientUxClearScreenFade();
