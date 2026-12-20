#pragma once
// Tongue-cut options / offsets owned by client_runtime.
#include <Windows.h>

extern bool g_optClientTongueCutHud;
extern int g_tongueCutStyle;
extern bool g_tongueCutAbs;
extern int g_tongueCutAlign;
extern int g_tongueCutOffX;
extern int g_tongueCutOffY;
extern int g_tongueCutScale;
extern bool g_tongueCutReady;
extern bool g_tongueCutResult;
extern bool g_tongueCutNetComp;
extern int g_tongueCutOffsetMs;
extern int g_tongueCutFlashMs;
extern int g_tongueCutAdjSel;

extern int g_offTonguePotentialTarget;
extern int g_offTongueStateNv;
extern int g_offTongueTipPos;
extern int g_offTongueOwner;
extern int g_offPounceAttacker;
extern int g_offJockeyAttacker;
extern int g_offCarryAttacker;
extern int g_offPummelAttacker;
extern int g_offActiveWeapon;
extern int g_offModelIndex;
extern int g_offViewOffset;
extern int g_offIsGhost;
extern int g_offIsIncapacitated;
extern int g_offCustomAbility;
extern int g_offTeam;
extern int g_offLifeState;
extern int g_offZombieClass;
extern int g_offOrigin;
extern int g_offNetGestureActivity;
extern int g_offNetGestureStartTime;

extern bool g_netGraphHudHaveNet;
extern DWORD g_netGraphHudSampleAt;
extern float g_netGraphHudLerpMs;
extern float g_netGraphHudPingMs;
