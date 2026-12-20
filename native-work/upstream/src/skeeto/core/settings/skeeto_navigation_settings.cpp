#include "navigation/skeeto_navigation.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

extern bool g_optSupplyRadar;

static void NavigationSettingsSave(FILE* f) {
	if (!f) return;
	for (int i = 0; i < skeeto_nav::kSettingCount; ++i)
		fprintf(f, "%s=%d\n", skeeto_nav::Key(i), skeeto_nav::Get(i));
	for (int i = 0; i < skeeto_nav::kRadarSettingCount; ++i)
		fprintf(f, "%s=%d\n", skeeto_nav::RadarKey(i), skeeto_nav::RadarGet(i));
}

static void NavigationSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_strnicmp(key, "supply_radar_", 13)) {
		for (int i = 0; i < skeeto_nav::kRadarSettingCount; ++i) {
			if (_stricmp(key, skeeto_nav::RadarKey(i))) continue;
			if (sscanf(value, "%d", &v) != 1) return;
			skeeto_nav::RadarSet(i, v);
			if (i == 0) g_optSupplyRadar = skeeto_nav::RadarEnabled();
			return;
		}
		return;
	}
	if (!_strnicmp(key, "skeeto_nav_", 11)) {
		for (int i = 0; i < skeeto_nav::kSettingCount; ++i) {
			if (_stricmp(key, skeeto_nav::Key(i))) continue;
			if (sscanf(value, "%d", &v) != 1) return;
			skeeto_nav::Set(i, v);
			return;
		}
	}
}

void NavigationSettingsResetDefaults() {
	g_optSupplyRadar = false;
}

void NavigationSettingsLoadEnd() {
	g_optSupplyRadar = skeeto_nav::RadarEnabled();
}

struct NavigationSettingsReg {
	NavigationSettingsReg() {
		SkeetoSettingsRegister({ "navigation", &NavigationSettingsSave, &NavigationSettingsLoad, &NavigationSettingsResetDefaults });
	}
};
static NavigationSettingsReg g_navigationSettingsReg;