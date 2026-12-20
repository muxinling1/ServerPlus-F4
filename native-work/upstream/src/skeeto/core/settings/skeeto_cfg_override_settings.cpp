#include "settings/skeeto_cfg_override_settings.h"
#include "clientux/system/skeeto_cfg_override_externs.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

bool g_optCfgOverride = false;
bool g_optCfgOverrideRestore = false;
char g_cfgOverridePreset[kCfgOverridePresetMax]{};
bool g_cfgOvNeedScan = true;
bool g_cfgOvLoaded = false;

void CfgOverrideSettingsResetDefaults() {
	g_optCfgOverride = false;
	g_optCfgOverrideRestore = false;
	g_cfgOverridePreset[0] = 0;
	g_cfgOvNeedScan = true;
	g_cfgOvLoaded = false;
	g_cfgOvLineCount = 0;
	g_cfgOvPresetCount = 0;
	g_cfgOvPresetIdx = -1;
	g_cfgOvTouchedCount = 0;
}

static bool CfgOverrideKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_strnicmp(key, "cfg_override", 12)) return true;
	return !_strnicmp(key, "cvar_override", 13);
}

static void CfgOverrideCopyPresetValue(const char* value) {
	if (!value) return;
	while (*value == ' ' || *value == '\t') ++value;
	const char* end = value + strlen(value);
	while (end > value && (end[-1] == '\r' || end[-1] == '\n' || end[-1] == ' ' || end[-1] == '\t')) --end;
	const size_t valueLen = (size_t)(end - value);
	const size_t copyLen = valueLen < sizeof(g_cfgOverridePreset) - 1 ? valueLen : sizeof(g_cfgOverridePreset) - 1;
	memcpy(g_cfgOverridePreset, value, copyLen);
	g_cfgOverridePreset[copyLen] = 0;
	g_cfgOvNeedScan = true;
	g_cfgOvLoaded = false;
}

static void CfgOverrideSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"cfg_override=%d\n"
		"cfg_override_preset=%s\n"
		"cfg_override_restore=%d\n",
		g_optCfgOverride ? 1 : 0,
		g_cfgOverridePreset[0] ? g_cfgOverridePreset : "",
		g_optCfgOverrideRestore ? 1 : 0);
}

static void CfgOverrideSettingsLoad(const char* key, const char* value) {
	if (!CfgOverrideKeyOwned(key) || !value) return;
	int v = 0;
	if (!_stricmp(key, "cfg_override") && sscanf(value, "%d", &v) == 1) {
		g_optCfgOverride = v != 0;
	} else if (!_stricmp(key, "cvar_override") && sscanf(value, "%d", &v) == 1) {
		g_optCfgOverride = v != 0;
	} else if (!_stricmp(key, "cfg_override_restore") && sscanf(value, "%d", &v) == 1) {
		g_optCfgOverrideRestore = v != 0;
	} else if (!_stricmp(key, "cfg_override_preset")) {
		CfgOverrideCopyPresetValue(value);
	} else if (!_stricmp(key, "cvar_override_preset")) {
		CfgOverrideCopyPresetValue(value);
	}
}

struct CfgOverrideSettingsReg {
	CfgOverrideSettingsReg() {
		SkeetoSettingsRegister({ "cfg_override", &CfgOverrideSettingsSave, &CfgOverrideSettingsLoad, &CfgOverrideSettingsResetDefaults });
	}
};
static CfgOverrideSettingsReg g_cfgOverrideSettingsReg;