#pragma once
// Third-person shoulder aim correction — true TU API.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <atomic>
#include <cstdint>

extern bool g_optClientTpsAim;

// Shared ClientMode fingerprint (FreeCam chains the same CreateMove hook).
extern std::atomic<void*> g_tpsAimOriginal;
extern void** g_tpsAimSlot;
extern void* g_tpsAimMode;
extern uint8_t* g_tpsAimClient;
extern bool g_tpsAimResolved;
extern bool g_tpsAimRejected;

bool TpsAimResolve();
bool TpsAimIsPrimaryMode(void* self);
void TpsAimPaintPump();
void SurfDrawTpsAimCenter();
void SurfDrawThirdPersonAimMarker();
const wchar_t* TpsAimStateText();
bool XhairThirdPersonActive();
bool TpsAimCenterOverlayActive();

bool TpsAimAacEnabled();
void TpsAimSetEnabled(bool on);
void TpsAimSetAac(bool on);
bool TpsAimToggleEnabled();
bool TpsAimToggleAac();

bool TpsAimMenuKey(int digit);
void TpsAimSettingsResetDefaults();
void TpsAimRequestReset();
void TpsAimOnPlayerLifecycle(int userid);
void SkCmd_TpsAim(int* cmd);
