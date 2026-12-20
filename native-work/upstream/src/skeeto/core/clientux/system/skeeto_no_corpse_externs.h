#pragma once
// Options / offsets owned by client_runtime; consumed by no_corpse TU.
#include <Windows.h>
#include <atomic>
#include "shared/skeeto_client_perf_types.h"
#include "settings/skeeto_listen_local_settings.h"

extern bool g_optClientNoCorpseSi;
extern bool g_optClientNoCorpseCi;
extern bool g_optClientNoGroundCorpses;
extern bool g_optClientNoModelDecals;
extern bool g_optClientCorpseDissolve;
extern bool g_optClientCorpseDissolveCi;
extern bool g_optClientPerf[kClientPerfGroupCount];
extern int g_glowStateColor[kGlowStateCvarCount];
extern int g_dissCiHurtN;
extern DWORD g_dissRagCleanNextAt;
extern bool g_optClientDissolveRagClean;
extern int g_optClientDissolveMs;
extern int g_optClientDissolveType;
extern bool g_optClientDirectorHud;
extern bool g_optClientForceFog;
extern bool g_optClientForceFarZ;
extern bool g_optClientForceMeleeSwing;
extern bool g_optClientForceFlashlight;
extern bool g_optClientDisableWeather;
extern bool g_optClientFullbright;
extern bool g_optClientDisableFirstPersonTracers;
extern bool g_optClientDisableColorCorrection;
extern bool g_optClientDisableColorCorrectionEntities;
extern bool g_optGunDebugSpread;
extern bool g_optIncapRoll;
extern bool g_optScorch;
extern bool g_localDebugHitboxesApplied;
extern bool g_clientPerfDirty;
extern int g_clientFlashlightBrightnessQ;
extern int g_survivorGlowBlurPct;
extern int g_survivorGlowBrightnessPct;
extern std::atomic<bool> g_paintLoading;
extern int g_offEffects;
extern int g_offRenderMode;
extern int g_offClrRender;
extern int g_offHealthCommon;
extern int g_offLifeStateCommon;
extern int g_offOriginCommon;
