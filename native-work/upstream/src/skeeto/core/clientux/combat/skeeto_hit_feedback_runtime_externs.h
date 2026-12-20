#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <atomic>

// Bus-owned state still shared with hit-feedback / SI-health runtime.

extern std::atomic<DWORD> g_meleeAttackUntil;
extern std::atomic<DWORD> g_lastLocalGunImpactAt;
extern std::atomic_bool g_hitDetectArmed;

extern DWORD g_suppressCommonHitUntil;
extern bool g_pendingCommonHit;
extern DWORD g_pendingCommonHitAt;
extern float g_lastImpactPos[3];
extern bool g_haveImpactPos;

extern int g_hpDropN;
extern std::atomic_bool g_hpDropsPending;
extern int g_damageEventCount;
extern std::atomic_bool g_damageEventsPending;

void FxHpCsEnsure();
bool FeedbackLocalSurvivorActive();
bool HitModeSiAllowed();
bool HitModeCiAllowed();
bool DissCiWanted();
void DissCiHurtNote(int idx, void* ent);
void LocalPlayResetHpLives();
bool NeedGunHitAttribution();

void DrainHpDropQueue();
void CheckpointDmgReset();

extern CRITICAL_SECTION g_fxHpCs;
using DispatchParticleFn = void(__cdecl*)(const char*, float*, float*, int, int, int);
extern DispatchParticleFn g_dispatch;
extern float g_fxOrigin[3];
extern float g_fxAngles[3];
extern int g_feedbackLogLeft;
const char* NormSoundSample(const char* relativePath);