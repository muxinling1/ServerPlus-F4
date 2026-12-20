#pragma once

extern int g_optHitMode;
extern bool g_optSiVisual;
extern bool g_optSiSound;
extern bool g_optFeedbackWorkshopRecovery;
extern bool g_optFf;
extern bool g_optSkeetoParticlePlatform;
extern int g_skeetoParticleManifestLimit;
extern int g_feedbackStreakWindowSec;
extern bool g_optBloodSplat;

void HitFeedbackSettingsLoadBegin();
void HitFeedbackSettingsLoadEnd();
void HitFeedbackClampStreakWindow();
bool HitFeedbackConsumeLegacyPtDispMigration();

bool HitFeedbackMenuParticlePlatformEffective();
int HitFeedbackMenuParticlePlatformCmdOverride();
bool HitFeedbackMenuCatalogRecoveryDone();
void HitFeedbackMenuCycleStreakWindow(int dir);
void HitFeedbackMenuPrecache(const char* reason);
void HitFeedbackMenuOnKillFxEnabled();
void HitFeedbackMenuOnIconDisabled();
void HitFeedbackMenuOnBloodSplatDisabled();
void HitFeedbackMenuNoteBottom(int designY);
void HitFeedbackMenuResetStyleStreaks();
extern int g_menuContentBottom;