#include "settings/skeeto_client_visual_settings.h"

#include "settings/skeeto_settings_registry.h"
#include "clientux/system/skeeto_bot_names.h"

#include <cstring>

bool g_optClientInfectedHp = false;
bool g_optClientInfectedHpCompact = false;

bool g_optClientDmgNum = false;
const int kDmgNumSizeVals[kDmgNumSizeN] = { 16, 20, 24, 28, 32, 36 };
int g_optClientDmgNumSize = 24;
DmgNumMotion g_dmgNumMotion = DmgNumMotion::Scatter;
int g_optClientDmgCritThresh = 3;
int g_optClientDmgCritThresh2 = 2;

bool g_optClientDirectorHud = false;
bool g_optClientForceFog = false;
bool g_optClientForceFarZ = false;
bool g_optClientForceMeleeSwing = false;
bool g_optClientForceFlashlight = false;
bool g_optClientDisableWeather = false;
bool g_optClientFullbright = false;
SceneViewSettings g_sceneView;
bool g_optClientNoGroundCorpses = false;
bool g_optClientNoModelDecals = false;
bool g_optClientDisableColorCorrection = false;
bool g_optClientDisableColorCorrectionEntities = false;
bool g_optClientDisableFirstPersonTracers = false;

static constexpr int kDmgCritThreshVals[kDmgCritThreshN] = { 0, 50, 80, 100, 150, 200 };
static constexpr int kDmgCritThresh2Vals[kDmgCritThresh2N] = { 100, 150, 200, 250, 300, 400, 500 };

int ClientDmgNumFontPx() {
	int v = g_optClientDmgNumSize;
	int best = kDmgNumSizeVals[2];
	int bestDelta = 1000;
	for (int i = 0; i < kDmgNumSizeN; ++i) {
		const int d = v < kDmgNumSizeVals[i] ? kDmgNumSizeVals[i] - v : v - kDmgNumSizeVals[i];
		if (d < bestDelta) { bestDelta = d; best = kDmgNumSizeVals[i]; }
	}
	return best;
}

int ClientDmgNumCritFontPx() {
	const int base = ClientDmgNumFontPx();
	int px = (base * 34 + 12) / 24;
	if (px < base + 4) px = base + 4;
	if (px > 64) px = 64;
	return px;
}

int ClientDmgCritThreshValue() {
	int i = g_optClientDmgCritThresh;
	if (i < 0) i = 0;
	if (i >= kDmgCritThreshN) i = kDmgCritThreshN - 1;
	return kDmgCritThreshVals[i];
}

int ClientDmgCritThresh2Value() {
	int i = g_optClientDmgCritThresh2;
	if (i < 0) i = 0;
	if (i >= kDmgCritThresh2N) i = kDmgCritThresh2N - 1;
	const int first = ClientDmgCritThreshValue();
	return kDmgCritThresh2Vals[i] < first ? first : kDmgCritThresh2Vals[i];
}

void ClientVisualSettingsClampDmgCrit() {
	if (g_optClientDmgCritThresh < 0) g_optClientDmgCritThresh = 0;
	if (g_optClientDmgCritThresh >= kDmgCritThreshN) g_optClientDmgCritThresh = kDmgCritThreshN - 1;
	if (g_optClientDmgCritThresh2 < 0) g_optClientDmgCritThresh2 = 0;
	if (g_optClientDmgCritThresh2 >= kDmgCritThresh2N) g_optClientDmgCritThresh2 = kDmgCritThresh2N - 1;
	while (g_optClientDmgCritThresh2 < kDmgCritThresh2N - 1
		&& kDmgCritThresh2Vals[g_optClientDmgCritThresh2] < ClientDmgCritThreshValue())
		++g_optClientDmgCritThresh2;
}

int ClientDmgCritTier(int damage) {
	const int first = ClientDmgCritThreshValue();
	if (first <= 0 || damage < first) return 0;
	return damage > ClientDmgCritThresh2Value() ? 2 : 1;
}

bool ClientDmgNumCycleSize(int dir) {
	const int cur = ClientDmgNumFontPx();
	int idx = 0;
	for (int i = 0; i < kDmgNumSizeN; ++i)
		if (kDmgNumSizeVals[i] == cur) { idx = i; break; }
	const int next = idx + (dir >= 0 ? 1 : -1);
	if (next < 0 || next >= kDmgNumSizeN) return false;
	g_optClientDmgNumSize = kDmgNumSizeVals[next];
	ClientDmgNumOnSizeChanged();
	return true;
}

static bool g_clientVisualDirectorHudLoaded = false;

void ClientVisualSettingsResetDefaults() {
	g_sceneView = {};
	g_optClientBotNames = false;
	memset(g_clientBotNames, 0, sizeof(g_clientBotNames));
	memset(g_clientBotNamesUtf8, 0, sizeof(g_clientBotNamesUtf8));
	BotNameResetLocalizationCaches();
	g_optClientInfectedHp = false;
	g_optClientInfectedHpCompact = false;
	g_optClientDmgNum = false;
	g_optClientDmgNumSize = 24;
	g_dmgNumMotion = DmgNumMotion::Scatter;
	g_optClientDmgCritThresh = 3;
	g_optClientDmgCritThresh2 = 2;
	g_optClientDirectorHud = false;
	g_optClientForceFog = false;
	g_optClientForceFarZ = false;
	g_optClientForceMeleeSwing = false;
	g_optClientForceFlashlight = false;
	g_optClientDisableWeather = false;
	g_optClientFullbright = false;
	g_optClientDisableFirstPersonTracers = false;
	g_optClientNoGroundCorpses = false;
	g_optClientNoModelDecals = false;
	g_optClientDisableColorCorrection = false;
	g_optClientDisableColorCorrectionEntities = false;
	g_optSpotlightVision = false;
	g_spotlightBrightnessPct = 115;
	g_spotlightRadius = 350;
	g_spotlightColorR = 235;
	g_spotlightColorG = 240;
	g_spotlightColorB = 230;
	g_spotlightMenuSel = 0;
}

void ClientVisualSettingsLoadBegin() {
	g_clientVisualDirectorHudLoaded = false;
}

static void ClientVisualSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "scene_steady=%d\n", g_sceneView.steady);
	ClientVisualSettingsClampDmgCrit();
	fprintf(f,
		"client_infected_hp=%d\n"
		"client_infected_hp_compact=%d\n"
		"client_dmg_num=%d\n"
		"client_dmg_num_size=%d\n"
		"client_dmg_num_motion=%d\n"
		"client_dmg_crit_thresh=%d\n"
		"client_dmg_crit_thresh2=%d\n"
		"client_director_hud=%d\n"
		"client_force_fog=%d\n"
		"client_force_farz=%d\n"
		"client_force_melee_swing=%d\n"
		"client_force_flashlight=%d\n"
		"client_no_model_decals=%d\n"
		"client_disable_colorcorrection=%d\n"
		"client_disable_colorcorrection_entities=%d\n"
		"client_spotlight_vision=%d\n"
		"client_spotlight_brightness=%d\n"
		"client_spotlight_radius=%d\n"
		"client_spotlight_color=%d,%d,%d\n",
		g_optClientInfectedHp ? 1 : 0,
		g_optClientInfectedHpCompact ? 1 : 0,
		g_optClientDmgNum ? 1 : 0,
		ClientDmgNumFontPx(),
		static_cast<int>(g_dmgNumMotion),
		g_optClientDmgCritThresh,
		g_optClientDmgCritThresh2,
		g_optClientDirectorHud ? 1 : 0,
		g_optClientForceFog ? 1 : 0,
		g_optClientForceFarZ ? 1 : 0,
		g_optClientForceMeleeSwing ? 1 : 0,
		g_optClientForceFlashlight ? 1 : 0,
		g_optClientNoModelDecals ? 1 : 0,
		g_optClientDisableColorCorrection ? 1 : 0,
		g_optClientDisableColorCorrectionEntities ? 1 : 0,
		g_optSpotlightVision ? 1 : 0,
		g_spotlightBrightnessPct,
		g_spotlightRadius,
		g_spotlightColorR, g_spotlightColorG, g_spotlightColorB);
	fprintf(f, "client_bot_names=%d\n", g_optClientBotNames ? 1 : 0);
	for (int i = 0; i < kBotNameCount; ++i) {
		char utf8[96]{};
		BotNameToUtf8(i, utf8, (int)sizeof(utf8));
		fprintf(f, "client_bot_name_%s=%s\n", kBotNameDefs[i].setting, utf8);
	}
	fprintf(f, "client_no_ground_corpses=%d\n", g_optClientNoGroundCorpses ? 1 : 0);
	fprintf(f,
		"client_disable_firstperson_tracers=%d\n"
		"client_disable_weather=%d\n"
		"client_fullbright=%d\n",
		g_optClientDisableFirstPersonTracers ? 1 : 0,
		g_optClientDisableWeather ? 1 : 0,
		g_optClientFullbright ? 1 : 0);
}

static void ClientVisualSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "scene_steady") && sscanf(value, "%d", &v) == 1) {
		g_sceneView.steady = v != 0;
		return;
	}
	if (!_stricmp(key, "client_bot_names") && sscanf(value, "%d", &v) == 1) {
		g_optClientBotNames = v != 0;
		return;
	}
	for (int i = 0; i < kBotNameCount; ++i) {
		char prefix[48]{};
		snprintf(prefix, sizeof(prefix), "client_bot_name_%s", kBotNameDefs[i].setting);
		if (!_stricmp(key, prefix)) {
			BotNameLoadUtf8Value(i, value);
			return;
		}
	}
	if (!_stricmp(key, "client_infected_hp") && sscanf(value, "%d", &v) == 1) {
		g_optClientInfectedHp = v != 0;
		return;
	}
	if (!_stricmp(key, "client_infected_hp_compact") && sscanf(value, "%d", &v) == 1) {
		g_optClientInfectedHpCompact = v != 0;
		return;
	}
	if (!_stricmp(key, "local_infected_hp") && sscanf(value, "%d", &v) == 1) {
		g_optClientInfectedHp = v != 0;
		return;
	}
	if (!_stricmp(key, "client_dmg_num") && sscanf(value, "%d", &v) == 1) {
		g_optClientDmgNum = v != 0;
		return;
	}
	if (!_stricmp(key, "client_dmg_num_size") && sscanf(value, "%d", &v) == 1) {
		g_optClientDmgNumSize = v;
		g_optClientDmgNumSize = ClientDmgNumFontPx();
		return;
	}
	if (!_stricmp(key, "client_dmg_num_motion") && sscanf(value, "%d", &v) == 1) {
		if (v >= 0 && v < static_cast<int>(DmgNumMotion::Count))
			g_dmgNumMotion = static_cast<DmgNumMotion>(v);
		return;
	}
	if (!_stricmp(key, "client_dmg_crit_thresh") && sscanf(value, "%d", &v) == 1) {
		if (v < 0) v = 0;
		if (v >= kDmgCritThreshN) v = kDmgCritThreshN - 1;
		g_optClientDmgCritThresh = v;
		return;
	}
	if (!_stricmp(key, "client_dmg_crit_thresh2") && sscanf(value, "%d", &v) == 1) {
		if (v < 0) v = 0;
		if (v >= kDmgCritThresh2N) v = kDmgCritThresh2N - 1;
		g_optClientDmgCritThresh2 = v;
		return;
	}
	if (!_stricmp(key, "client_director_hud") && sscanf(value, "%d", &v) == 1) {
		if (!g_clientVisualDirectorHudLoaded) {
			g_clientVisualDirectorHudLoaded = true;
			g_optClientDirectorHud = v != 0;
		}
		return;
	}
	if (!_stricmp(key, "client_force_fog") && sscanf(value, "%d", &v) == 1) {
		g_optClientForceFog = v != 0;
		return;
	}
	if (!_stricmp(key, "client_force_farz") && sscanf(value, "%d", &v) == 1) {
		g_optClientForceFarZ = v != 0;
		return;
	}
	if (!_stricmp(key, "client_force_melee_swing") && sscanf(value, "%d", &v) == 1) {
		g_optClientForceMeleeSwing = v != 0;
		return;
	}
	if (!_stricmp(key, "client_force_flashlight") && sscanf(value, "%d", &v) == 1) {
		g_optClientForceFlashlight = v != 0;
		return;
	}
	if (!_stricmp(key, "client_disable_weather") && sscanf(value, "%d", &v) == 1) {
		g_optClientDisableWeather = v != 0;
		return;
	}
	if (!_stricmp(key, "client_fullbright") && sscanf(value, "%d", &v) == 1) {
		g_optClientFullbright = v != 0;
		return;
	}
	if (!_stricmp(key, "client_disable_firstperson_tracers") && sscanf(value, "%d", &v) == 1) {
		g_optClientDisableFirstPersonTracers = v != 0;
		return;
	}
	if (!_stricmp(key, "client_no_ground_corpses") && sscanf(value, "%d", &v) == 1) {
		g_optClientNoGroundCorpses = v != 0;
		return;
	}
	if (!_stricmp(key, "client_no_model_decals") && sscanf(value, "%d", &v) == 1) {
		g_optClientNoModelDecals = v != 0;
		return;
	}
	if (!_stricmp(key, "client_disable_colorcorrection") && sscanf(value, "%d", &v) == 1) {
		g_optClientDisableColorCorrection = v != 0;
		return;
	}
	if (!_stricmp(key, "client_disable_colorcorrection_entities") && sscanf(value, "%d", &v) == 1) {
		g_optClientDisableColorCorrectionEntities = v != 0;
		return;
	}
	if (!_stricmp(key, "client_spotlight_vision") && sscanf(value, "%d", &v) == 1) {
		g_optSpotlightVision = v != 0;
		return;
	}
	if (!_stricmp(key, "client_spotlight_brightness") && sscanf(value, "%d", &v) == 1) {
		g_spotlightBrightnessPct = v;
		if (g_spotlightBrightnessPct < kSpotlightBrightnessMin)
			g_spotlightBrightnessPct = kSpotlightBrightnessMin;
		if (g_spotlightBrightnessPct > kSpotlightBrightnessMax)
			g_spotlightBrightnessPct = kSpotlightBrightnessMax;
		return;
	}
	if (!_stricmp(key, "client_spotlight_radius") && sscanf(value, "%d", &v) == 1) {
		g_spotlightRadius = v;
		if (g_spotlightRadius < kSpotlightRadiusMin) g_spotlightRadius = kSpotlightRadiusMin;
		if (g_spotlightRadius > kSpotlightRadiusMax) g_spotlightRadius = kSpotlightRadiusMax;
		return;
	}
	if (!_stricmp(key, "client_spotlight_color")) {
		int r = 0, g = 0, b = 0;
		if (sscanf(value, "%d,%d,%d", &r, &g, &b) == 3) {
			g_spotlightColorR = r < 0 ? 0 : (r > 255 ? 255 : r);
			g_spotlightColorG = g < 0 ? 0 : (g > 255 ? 255 : g);
			g_spotlightColorB = b < 0 ? 0 : (b > 255 ? 255 : b);
		}
	}
}

struct ClientVisualSettingsReg {
	ClientVisualSettingsReg() {
		SkeetoSettingsRegister({ "client_visual", &ClientVisualSettingsSave, &ClientVisualSettingsLoad });
	}
};
static ClientVisualSettingsReg g_clientVisualSettingsReg;