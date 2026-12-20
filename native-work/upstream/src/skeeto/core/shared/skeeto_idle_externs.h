#pragma once
// Idle flashlight / view / person / weapon — state owned by idle TU or bus opts.
#include <Windows.h>
extern bool g_optClientIdleFlashlight;
extern bool g_optClientIdlePersonRestore;
extern bool g_optClientIdleViewRestore;
extern bool g_optClientIdleWepRestore;
extern DWORD g_idleSwapHudQuietUntil;
extern bool g_idleViewArmed;
extern bool g_idleViewCapturePending;
extern bool g_idleViewHaveSnapshot;
extern int g_localUserId;
extern int g_offEffects;
