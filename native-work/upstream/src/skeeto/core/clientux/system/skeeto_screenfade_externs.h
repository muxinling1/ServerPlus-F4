#pragma once
// Options / gun-feel state owned by client_runtime; consumed by screenfade TU.
#include <Windows.h>

extern bool g_optClientLowAmmoClick;
extern bool g_optClientHealthCue;
extern bool g_optClientHealFade;
extern bool g_optClientReloadClank;
extern bool g_optClientLowHealthCue;
extern bool g_optClientLowAmmoSound;
extern bool g_optClientClankReload;
extern bool g_optClientEmptyMagSound;
extern bool g_optClientShellImpact;
extern bool g_optGunFeel;
extern bool g_optGunReverb;
extern bool g_optParry;
extern bool g_optParryWhiteFlash;
extern bool g_optPauseSampling;
extern bool g_optClientDspLock;
extern int g_optSfxVol;
extern int g_gunFeelGain;
extern int g_gunFeelPreset;
extern char g_gunFeelTail[160];
extern DWORD g_gunFeelTailAt;
extern float g_gunFeelTailVol;
extern int g_gunFeelTailPitch;
extern DWORD g_gunFeelWaitSince;
extern DWORD g_gunFeelWaitUntil;
extern int g_offInReload;
extern int g_localUserId;

void GunFeelStop();
bool GunFeelCopyNoted(char* out, int cap, DWORD* atOut);
