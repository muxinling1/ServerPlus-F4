#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

struct RecvTable;

// SI HP proxy, drop queue, checkpoint boss dmg, infected HP bar (Phase F-extra wave 6).

void SiHealthProxyResolveBegin();
int SiHealthProxyHookCount();
bool SiHealthHookRecvTable(RecvTable* table, const char* className);

void SiHealthSampleMeleeWindow();
void SiHealthResetCombatCache();
void SiHealthHitArmTick(bool playable);
void SiHealthCheckpointDmgPaintPump();
void SiHealthInfectedHpPaint();
void SiHealthOnHpLifeEvent(void* ev, bool spawn);

void LocalPlayResetHpLives();
bool LocalPlayEntIsDead(void* ent);
float LocalPlayHeadLift(int zc);

unsigned SiDamageGeneration(int ent);
unsigned SiDamageEpoch();

void DrainHpDropQueue();
void CheckpointDmgReset();

extern int g_hpTrackEnt;
extern DWORD g_hpTrackUntil;
extern int g_ckptWitchCachedId;
extern int g_ckptTankCachedId;
