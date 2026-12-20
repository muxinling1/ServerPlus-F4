#pragma once
// Hold-to-fire for semi-autos + shotgun auto-reload — true TU API.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void HoldSemiSettingsResetDefaults();
void ClientUxHoldSemiPump();
void ClampHoldSemiRate();
void HoldSemiShutdownHookThread();
void HoldSemiRequestStop();
void HoldSemiReleaseOwnedInput();
DWORD HoldSemiCycleBaseMs();
DWORD HoldSemiReleaseMs();
DWORD HoldSemiCycleSpanMs();

bool HoldSemiMenuKey(int digit);
const wchar_t* HoldSemiStatusText();
unsigned HoldSemiClickCount();
unsigned HoldSemiClickFailCount();
