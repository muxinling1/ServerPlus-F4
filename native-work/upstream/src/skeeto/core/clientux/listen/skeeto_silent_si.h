#pragma once
#include <Windows.h>

void SilentSiTick();
void SilentSiWarningHudPaint();
void SilentSiOnPlayerSpawn(void* ev);
void SilentSiClear(bool suppressExisting = false);
bool SilentSiPrepareSounds();
bool SilentSiPlayerSpanReadable(void* entity);
extern bool g_silentSiSoundsPrepared;

void SilentSiMenuInvalidatePrepared();
void SilentSiMenuArmProximitySlots();
void SilentSiMenuScheduleTestIfInGame();
void ClampSiWarningHud();
