#pragma once

// Listen-host INI keys (local_* / necola_autoload). Runtime apply stays in client_runtime (Phase D).

extern bool g_optNecolaAutoload;

extern int g_optLocalTick;
extern int g_optLocalNb;
extern bool g_optLocalAllow0Lerp;
extern int g_optLocalLerp;
extern bool g_optLocalIdleSolo;
extern bool g_optLocalIdleNoDelay;
extern int g_optLocalAa;
extern bool g_optLocalCharChange;
extern bool g_optLocalBug;
extern bool g_optLocalBugBox;
extern bool g_optLocalDirector;
extern bool g_optLocalNoFall;
extern bool g_optLocalMeleeScriptTiming;
extern bool g_optLocalPausable;
extern bool g_optLocalBlockSmoker;
extern bool g_optLocalExpandedSlots;
extern int g_optLocalSlotCapacity;

extern bool g_localDirectorAbs;
extern int g_localDirectorAlign;
extern int g_localDirectorOffX;
extern int g_localDirectorOffY;
extern int g_localDirectorFont;
extern int g_localDirectorScale;

extern bool g_optLocalViewRoll;
extern int g_optLocalViewRollAngle;
extern int g_optLocalViewRollSpeed;
extern int g_viewRollAdjSel;

extern bool g_optLocalDebugNoise;
extern bool g_optLocalDebugSpawnAreas;
extern bool g_optLocalDebugHitboxes;
extern int g_optLocalDebugFootsteps;
extern bool g_optLocalDebugInferno;
extern bool g_optLocalDebugChainsaw;
extern bool g_optLocalDebugShowSwings;
extern bool g_optLocalDebugExplosiveRadius;
extern bool g_optLocalDebugTongue;
extern bool g_optLocalDebugTankRock;
extern bool g_optLocalDebugVomit;

void ListenLocalSettingsResetDefaults();
void ClampListenOpts();
int ListenCycleTick(int cur);
int ListenCycleLerp(int cur);
int ListenCycleAa(int cur);
void ClampLocalDirectorHud();
void LocalDirectorResetPos();
void ClampLocalViewRollAngle();
void ClampLocalViewRollSpeed();