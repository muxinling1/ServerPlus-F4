#pragma once
// Shared runtime hooks for Phase E hub menu TUs (paint/key); not a feature settings dump.
#include <atomic>

void BackgroundApplyConfig();
extern std::atomic_bool g_backgroundCoreInitialized;
extern std::atomic_bool g_backgroundShutdownPending;
extern void* g_backgroundVolumeVar;

void LogOpenIfEnabled();
void LogClose();
extern bool g_debugLogLaunch;
extern bool g_optDebugLog;

void ParrySoundRefreshList();
extern int g_viewRollAdjSel;
void MenuAdjustViewRoll(int delta);
void MenuAdjustDissolveMs(int delta);
inline constexpr int kDissMsStep = 50;

void MemoryHudRequestManualClear();
void MemoryHudCancelAutoClearPending();
void IdleFlashlightResetState(const char* reason);
void IdleViewRestoreReset(const char* reason);
void IdlePersonRestoreReset();
void IdleWepRestoreReset(const char* reason);
void SilentSiClear(bool inGame);
bool SilentSiPrepareSounds();
extern bool g_reloadOverlaySuppressXhair;

extern bool g_optClientIdleFlashlight;
extern bool g_optClientIdleViewRestore;
extern bool g_optClientIdlePersonRestore;
extern bool g_optClientIdleWepRestore;
extern bool g_optClientAutoClearDatacache;
extern wchar_t g_botNameMenuStatus[128];
extern int g_wmsMenuSel;

bool OverlayHudEditPage(int page);