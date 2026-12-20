#include "settings/skeeto_clientux_settings.h"

#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

bool g_optBossHitActiveOnly = true;

bool g_optClientSilentSi = false;
bool g_optClientSilentSiProximity = true;
int g_optClientSilentSiSource = 0;

bool g_optWModelScale = false;
float g_optWModelScaleSi = 1.f;
float g_optWModelScaleCommon = 1.f;

bool g_optClientHideBackItems = false;
bool g_optClientBackItemHidden[(int)ClientBackItemCategory::Count]{};

bool g_optClientSoundVolume = false;
int g_optClientSoundVolStep = 1;
int g_optClientGunfireVol = 100;
int g_optClientWeaponHandlingVol = 100;
int g_optClientMeleeVol = 100;
int g_optClientChainsawVol = 100;
int g_optClientFootstepVol = 100;
int g_optClientSurvivorVoiceVol = 100;
int g_optClientSpecialInfectedVol = 100;
int g_optClientCommonInfectedVol = 100;
int g_optClientTankVol = 100;
int g_optClientWitchVol = 100;
int g_optClientExplosionVol = 100;
int g_optClientThrowableVol = 100;
int g_optClientAmbientVol = 100;
int g_optClientUiVol = 100;
int g_optClientVehicleVol = 100;
int g_optClientItemVol = 100;
int g_optClientScriptCueVol = 100;

static constexpr const char* kClientBackItemCategoryKeys[(int)ClientBackItemCategory::Count] = {
	"client_hide_back_medicine",
	"client_hide_back_medical",
	"client_hide_back_throwables",
	"client_hide_back_tongue",
};

void ClientUxSettingsResetDefaults() {
	g_optBossHitActiveOnly = true;
	g_optClientSilentSi = false;
	g_optClientSilentSiProximity = true;
	g_optClientSilentSiSource = 0;
	g_optClientHideBackItems = false;
	for (int i = 0; i < (int)ClientBackItemCategory::Count; ++i)
		g_optClientBackItemHidden[i] = false;
	g_clientFlashlightBrightnessQ = 1;
	g_optClientSoundVolume = false;
	g_optClientSoundVolStep = 1;
	g_optClientGunfireVol = 100;
	g_optClientWeaponHandlingVol = 100;
	g_optClientMeleeVol = 100;
	g_optClientChainsawVol = 100;
	g_optClientFootstepVol = 100;
	g_optClientSurvivorVoiceVol = 100;
	g_optClientSpecialInfectedVol = 100;
	g_optClientCommonInfectedVol = 100;
	g_optClientTankVol = 100;
	g_optClientWitchVol = 100;
	g_optClientExplosionVol = 100;
	g_optClientThrowableVol = 100;
	g_optClientAmbientVol = 100;
	g_optClientUiVol = 100;
	g_optClientVehicleVol = 100;
	g_optClientItemVol = 100;
	g_optClientScriptCueVol = 100;
	g_soundVolumeMenuSel = 0;
	g_soundVolumeAuxSel = -1;
}

void ClientUxSettingsClampVolumes() {
	int* values[] = {
		&g_optClientGunfireVol, &g_optClientWeaponHandlingVol,
		&g_optClientMeleeVol, &g_optClientChainsawVol, &g_optClientFootstepVol,
		&g_optClientSurvivorVoiceVol, &g_optClientSpecialInfectedVol,
		&g_optClientCommonInfectedVol, &g_optClientTankVol, &g_optClientWitchVol,
		&g_optClientExplosionVol, &g_optClientThrowableVol, &g_optClientAmbientVol,
		&g_optClientUiVol, &g_optClientVehicleVol, &g_optClientItemVol,
		&g_optClientScriptCueVol,
	};
	for (int* value : values) {
		if (*value < 0) *value = 0;
		if (*value > kSoundVolumeMax) *value = kSoundVolumeMax;
	}
}

void ClientUxSettingsClampVolStep() {
	if (g_optClientSoundVolStep != 1 && g_optClientSoundVolStep != 5
		&& g_optClientSoundVolStep != 10 && g_optClientSoundVolStep != 20)
		g_optClientSoundVolStep = 1;
}

static void ClampWModelScaleFloat(float* value) {
	if (!(*value == *value)) *value = 1.f;
	if (*value < 0.10f) *value = 0.10f;
	if (*value > 5.00f) *value = 5.00f;
}

static void ClientUxSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_silent_si=%d\n", g_optClientSilentSi ? 1 : 0);
	fprintf(f, "client_silent_si_proximity=%d\n", g_optClientSilentSiProximity ? 1 : 0);
	fprintf(f, "client_silent_si_source=%d\n", g_optClientSilentSiSource);
	fprintf(f, "wmodel_scale=%d\n", g_optWModelScale ? 1 : 0);
	fprintf(f, "wmodel_scale_si=%.3f\n", g_optWModelScaleSi);
	fprintf(f, "wmodel_scale_common=%.3f\n", g_optWModelScaleCommon);
	fprintf(f, "boss_hit_active_only=%d\n", g_optBossHitActiveOnly ? 1 : 0);
	fprintf(f, "client_flashlight_brightness_q=%d\n", g_clientFlashlightBrightnessQ);
	fprintf(f, "client_hide_back_items=%d\n", g_optClientHideBackItems ? 1 : 0);
	for (int i = 0; i < (int)ClientBackItemCategory::Count; ++i)
		fprintf(f, "%s=%d\n", kClientBackItemCategoryKeys[i], g_optClientBackItemHidden[i] ? 1 : 0);
	fprintf(f, "client_sound_volume=%d\n", g_optClientSoundVolume ? 1 : 0);
	fprintf(f, "client_sound_volume_step=%d\n", g_optClientSoundVolStep);
	fprintf(f, "client_gunfire_volume=%d\n", g_optClientGunfireVol);
	fprintf(f, "client_weapon_handling_volume=%d\n", g_optClientWeaponHandlingVol);
	fprintf(f, "client_melee_volume=%d\n", g_optClientMeleeVol);
	fprintf(f, "client_chainsaw_volume=%d\n", g_optClientChainsawVol);
	fprintf(f, "client_footstep_volume=%d\n", g_optClientFootstepVol);
	fprintf(f, "client_survivor_voice_volume=%d\n", g_optClientSurvivorVoiceVol);
	fprintf(f, "client_special_infected_volume=%d\n", g_optClientSpecialInfectedVol);
	fprintf(f, "client_common_infected_volume=%d\n", g_optClientCommonInfectedVol);
	fprintf(f, "client_tank_volume=%d\n", g_optClientTankVol);
	fprintf(f, "client_witch_volume=%d\n", g_optClientWitchVol);
	fprintf(f, "client_explosion_volume=%d\n", g_optClientExplosionVol);
	fprintf(f, "client_throwable_volume=%d\n", g_optClientThrowableVol);
	fprintf(f, "client_ambient_volume=%d\n", g_optClientAmbientVol);
	fprintf(f, "client_ui_volume=%d\n", g_optClientUiVol);
	fprintf(f, "client_vehicle_volume=%d\n", g_optClientVehicleVol);
	fprintf(f, "client_item_volume=%d\n", g_optClientItemVol);
	fprintf(f, "client_script_cue_volume=%d\n", g_optClientScriptCueVol);
}

static bool ClientUxSettingsLoadVolumeKey(const char* key, int v) {
	if (!_stricmp(key, "client_sound_volume")) {
		g_optClientSoundVolume = v != 0;
		return true;
	}
	if (!_stricmp(key, "client_sound_volume_step")) {
		g_optClientSoundVolStep = v;
		ClientUxSettingsClampVolStep();
		return true;
	}
	struct VolMap { const char* key; int* value; };
	static const VolMap kVolMap[] = {
		{"client_gunfire_volume", &g_optClientGunfireVol},
		{"client_weapon_handling_volume", &g_optClientWeaponHandlingVol},
		{"client_melee_volume", &g_optClientMeleeVol},
		{"client_chainsaw_volume", &g_optClientChainsawVol},
		{"client_footstep_volume", &g_optClientFootstepVol},
		{"client_survivor_voice_volume", &g_optClientSurvivorVoiceVol},
		{"client_special_infected_volume", &g_optClientSpecialInfectedVol},
		{"client_common_infected_volume", &g_optClientCommonInfectedVol},
		{"client_tank_volume", &g_optClientTankVol},
		{"client_witch_volume", &g_optClientWitchVol},
		{"client_explosion_volume", &g_optClientExplosionVol},
		{"client_throwable_volume", &g_optClientThrowableVol},
		{"client_ambient_volume", &g_optClientAmbientVol},
		{"client_ui_volume", &g_optClientUiVol},
		{"client_vehicle_volume", &g_optClientVehicleVol},
		{"client_item_volume", &g_optClientItemVol},
		{"client_script_cue_volume", &g_optClientScriptCueVol},
	};
	for (const VolMap& entry : kVolMap) {
		if (!_stricmp(key, entry.key)) {
			*entry.value = v;
			ClientUxSettingsClampVolumes();
			return true;
		}
	}
	return false;
}

static void ClientUxSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	float wms = 0.f;
	if (!_stricmp(key, "client_silent_si") && sscanf(value, "%d", &v) == 1)
		g_optClientSilentSi = v != 0;
	else if (!_stricmp(key, "client_silent_si_proximity") && sscanf(value, "%d", &v) == 1)
		g_optClientSilentSiProximity = v != 0;
	else if (!_stricmp(key, "client_silent_si_source") && sscanf(value, "%d", &v) == 1)
		g_optClientSilentSiSource = v == 1 ? 1 : 0;
	else if (!_stricmp(key, "wmodel_scale") && sscanf(value, "%d", &v) == 1)
		g_optWModelScale = v != 0;
	else if (!_stricmp(key, "wmodel_scale_si") && sscanf(value, "%f", &wms) == 1) {
		ClampWModelScaleFloat(&wms);
		g_optWModelScaleSi = wms;
	} else if (!_stricmp(key, "wmodel_scale_common") && sscanf(value, "%f", &wms) == 1) {
		ClampWModelScaleFloat(&wms);
		g_optWModelScaleCommon = wms;
	} else if (!_stricmp(key, "wmodel_scale_survivor") && sscanf(value, "%f", &wms) == 1) {
	} else if (!_stricmp(key, "wmodel_scale_collision") && sscanf(value, "%d", &v) == 1) {
	} else if (!_stricmp(key, "boss_hit_active_only") && sscanf(value, "%d", &v) == 1)
		g_optBossHitActiveOnly = v != 0;
	else if (!_stricmp(key, "client_flashlight_brightness_q") && sscanf(value, "%d", &v) == 1) {
		g_clientFlashlightBrightnessQ = v;
		if (g_clientFlashlightBrightnessQ < 0) g_clientFlashlightBrightnessQ = 0;
		if (g_clientFlashlightBrightnessQ > 12) g_clientFlashlightBrightnessQ = 12;
	} else if (!_stricmp(key, "client_hide_back_items") && sscanf(value, "%d", &v) == 1)
		g_optClientHideBackItems = v != 0;
	else if (sscanf(value, "%d", &v) == 1) {
		for (int i = 0; i < (int)ClientBackItemCategory::Count; ++i) {
			if (!_stricmp(key, kClientBackItemCategoryKeys[i])) {
				g_optClientBackItemHidden[i] = v != 0;
				return;
			}
		}
		ClientUxSettingsLoadVolumeKey(key, v);
	}
	if (!_stricmp(key, "client_ci_volume") || !_stricmp(key, "client_si_volume"))
		return;
}

struct ClientUxSettingsReg {
	ClientUxSettingsReg() {
		SkeetoSettingsRegister({ "client_ux", &ClientUxSettingsSave, &ClientUxSettingsLoad, &ClientUxSettingsResetDefaults });
	}
};
static ClientUxSettingsReg g_clientUxSettingsReg;