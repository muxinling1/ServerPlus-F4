#pragma once

enum class ClientBackItemCategory : unsigned char {
	Medicine, Medical, Throwables, Tongue, Count
};

constexpr int kSoundVolumeMax = 100;

extern bool g_optBossHitActiveOnly;

extern bool g_optClientSilentSi;
extern bool g_optClientSilentSiProximity;
extern int g_optClientSilentSiSource;

extern bool g_optWModelScale;
extern float g_optWModelScaleSi;
extern float g_optWModelScaleCommon;

extern bool g_optClientHideBackItems;
extern bool g_optClientBackItemHidden[(int)ClientBackItemCategory::Count];

extern int g_clientFlashlightBrightnessQ;

extern bool g_optClientSoundVolume;
extern int g_optClientSoundVolStep;
extern int g_optClientGunfireVol;
extern int g_optClientWeaponHandlingVol;
extern int g_optClientMeleeVol;
extern int g_optClientChainsawVol;
extern int g_optClientFootstepVol;
extern int g_optClientSurvivorVoiceVol;
extern int g_optClientSpecialInfectedVol;
extern int g_optClientCommonInfectedVol;
extern int g_optClientTankVol;
extern int g_optClientWitchVol;
extern int g_optClientExplosionVol;
extern int g_optClientThrowableVol;
extern int g_optClientAmbientVol;
extern int g_optClientUiVol;
extern int g_optClientVehicleVol;
extern int g_optClientItemVol;
extern int g_optClientScriptCueVol;
extern int g_soundVolumeMenuSel;
extern int g_soundVolumeAuxSel;

void ClientUxSettingsResetDefaults();
void ClientUxSettingsClampVolumes();
void ClientUxSettingsClampVolStep();