#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

// Both damage displays group individual hits from the first sample, without renewal.
inline constexpr DWORD kDmgMergeMs = 50;

void ClientUxPaintDmgNums();
void ClientUxDmgReset();
void ClientUxDmgClearKind(bool friendlyFire);
void ClientUxDmgOnSi(void* ent, int objectId, int dmg, int remainingHp = -1, int serverHitgroup = -1);
void ClientUxDmgOnFriendlyFire(int victimEnt, int dmg);
void ClientUxDmgOnWitchEnt(int entIdx, const float* pos, int dmg, int serverHitgroup = -1);
void ClientUxDmgConfirmDeath(int ent);
bool ClientDmgNumHasActiveSlots();
void ClientDmgNumInvalidateFonts();
