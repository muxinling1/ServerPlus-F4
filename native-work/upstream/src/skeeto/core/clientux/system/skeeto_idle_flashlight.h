#pragma once
// Idle flashlight / view / person / weapon restore — true TU
#include <Windows.h>
void IdleFlashlightSettingsResetDefaults();
void IdleFlashlightPump();
void IdleFlashlightRoundBoundary();
bool IdleFlashlightDeferredBrightness(float& value);
bool IdleFlashMuteActive();
void IdleFlashlightResetState(const char* why);
void IdleFlashlightOnSwap(const char* evName, int playerUid, int botUid);
void IdleViewRestorePump();
void IdleViewRestoreReset(const char* /*why*/);
void IdleViewRestoreOnSwap(const char* evName, int playerUid, int botUid);
void IdlePersonRestorePump();
void IdlePersonRestoreReset();
void IdlePersonRestoreOnSwap(const char* name, int player, int bot);
void IdleWepRestorePump();
void IdleWepRestoreReset(const char* /*why*/);
void IdleWepRestoreOnSwap(const char* evName, int playerUid, int botUid);
void IdleFlashlightBrightWrite(float v);
