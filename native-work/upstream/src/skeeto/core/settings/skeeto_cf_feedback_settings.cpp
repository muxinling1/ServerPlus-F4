#include "settings/skeeto_cf_feedback_settings.h"
#include "settings/skeeto_settings_registry.h"
#include "clientux/combat/skeeto_cf_feedback_runtime.h"
#include "bus/skeeto_proxy_bridge.h"

#include <cstdio>
#include <cstring>

static bool CfFeedbackKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_stricmp(key, "cf_feedback_mode")) return true;
	if (!_stricmp(key, "cf_feedback_scope")) return true;
	if (!_stricmp(key, "cf_defense")) return true;
	return !_stricmp(key, "cf_feedback_layout");
}

void CfFeedbackSettingsResetDefaults() {
	g_cfFeedbackMode = 0;
	g_cfFeedbackScope = 0;
	g_cfDefense = false;
	g_cfBioStarSize = 100; g_cfBioFlightSpeed = 100;
	g_cfChallengeStarSize = 100; g_cfChallengeFlightSpeed = 100;
	g_cfSideSize = 100; g_cfSideX = 97; g_cfSideY = 38;
	g_cfEnergySize = 180; g_cfEnergyX = 29; g_cfEnergyY = 100;
	g_cfBadgeSize = 100; g_cfBadgeX = 50; g_cfBadgeY = 80;
	g_cfHudReset = true;
}

// 新格式 13 个字段的顺序（与保存一致）。位置字段(X/Y)范围 0-100，大小/速度 30-250。
static int* const kLayoutFields[13] = {
	&g_cfBioStarSize, &g_cfBioFlightSpeed,
	&g_cfChallengeStarSize, &g_cfChallengeFlightSpeed,
	&g_cfSideSize, &g_cfSideX, &g_cfSideY,
	&g_cfEnergySize, &g_cfEnergyX, &g_cfEnergyY,
	&g_cfBadgeSize, &g_cfBadgeX, &g_cfBadgeY,
};
static bool kLayoutPos[13] = {
	false, false, false, false, false,
	true, true,            // SideX, SideY
	false, true, true,     // EnergySize, EnergyX, EnergyY
	false, true, true,     // BadgeSize, BadgeX, BadgeY
};

static bool CfFeedbackLoadSetting(const char* line) {
	int opt = 0;
	if (sscanf(line, "cf_feedback_mode=%d", &opt) == 1) {
		g_cfFeedbackMode = ClampAdd(opt, 0, 0, 2); return true;
	}
	if (sscanf(line, "cf_feedback_scope=%d", &opt) == 1) {
		g_cfFeedbackScope = ClampAdd(opt, 0, 0, 2); return true;
	}
	if (sscanf(line, "cf_defense=%d", &opt) == 1) {
		g_cfDefense = opt != 0; return true;
	}
	// 新格式：13 字段 + 末尾 0。
	int layout[14]{};
	if (sscanf(line, "cf_feedback_layout=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",
		&layout[0], &layout[1], &layout[2], &layout[3], &layout[4],
		&layout[5], &layout[6], &layout[7], &layout[8], &layout[9],
		&layout[10], &layout[11], &layout[12], &layout[13]) == 14) {
		for (int i = 0; i < 13; ++i)
			*kLayoutFields[i] = ClampAdd(layout[i], 0,
				kLayoutPos[i] ? 0 : 30, kLayoutPos[i] ? 100 : 250);
		return true;
	}
	// 旧格式：星点大小/速度两模式共用，加载后同时套用，保持旧观感。
	int oldLayout[12]{};
	if (sscanf(line, "cf_feedback_layout=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",
		&oldLayout[0], &oldLayout[1], &oldLayout[2], &oldLayout[3],
		&oldLayout[4], &oldLayout[5], &oldLayout[6], &oldLayout[7],
		&oldLayout[8], &oldLayout[9], &oldLayout[10], &oldLayout[11]) == 12) {
		int v[11];
		for (int i = 0; i < 11; ++i) {
			const bool pos = (i == 3 || i == 4 || i == 6 || i == 7 || i == 9 || i == 10);
			v[i] = ClampAdd(oldLayout[i], 0, pos ? 0 : 30, pos ? 100 : 250);
		}
		g_cfBioStarSize = g_cfChallengeStarSize = v[0];
		g_cfBioFlightSpeed = g_cfChallengeFlightSpeed = v[1];
		g_cfSideSize = v[2]; g_cfSideX = v[3]; g_cfSideY = v[4];
		g_cfEnergySize = v[5]; g_cfEnergyX = v[6]; g_cfEnergyY = v[7];
		g_cfBadgeSize = v[8]; g_cfBadgeX = v[9]; g_cfBadgeY = v[10];
		return true;
	}
	return false;
}

static void CfFeedbackSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "cf_feedback_mode=%d\ncf_feedback_scope=%d\n", g_cfFeedbackMode, g_cfFeedbackScope);
	fprintf(f, "cf_feedback_layout=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
		g_cfBioStarSize, g_cfBioFlightSpeed,
		g_cfChallengeStarSize, g_cfChallengeFlightSpeed,
		g_cfSideSize, g_cfSideX, g_cfSideY,
		g_cfEnergySize, g_cfEnergyX, g_cfEnergyY,
		g_cfBadgeSize, g_cfBadgeX, g_cfBadgeY, 0);
	fprintf(f, "cf_defense=%d\n", g_cfDefense ? 1 : 0);
}

static void CfFeedbackSettingsLoad(const char* key, const char* value) {
	if (!CfFeedbackKeyOwned(key) || !value) return;
	char line[160];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	CfFeedbackLoadSetting(line);
}

struct CfFeedbackSettingsReg {
	CfFeedbackSettingsReg() {
		SkeetoSettingsRegister({ "cf_feedback", &CfFeedbackSettingsSave,
			&CfFeedbackSettingsLoad, &CfFeedbackSettingsResetDefaults });
	}
};
static CfFeedbackSettingsReg g_cfFeedbackSettingsReg;
