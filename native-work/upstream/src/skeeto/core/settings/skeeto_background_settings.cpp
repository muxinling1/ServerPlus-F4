#include "settings/skeeto_background_settings.h"
#include "platform/skeeto_background_externs.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

bool g_optBackgroundEngine = false;
bool g_optBackgroundRandomStart = false;
int g_optBackgroundMp4Advance = SKEETO_BG_MP4_SEQUENTIAL;
char g_backgroundId[64]{};
int g_backgroundFit = -1;
int g_backgroundVolume = 100;

void BackgroundSettingsResetDefaults() {
	g_optBackgroundEngine = false;
	g_optBackgroundRandomStart = false;
	g_optBackgroundMp4Advance = SKEETO_BG_MP4_SEQUENTIAL;
	g_backgroundId[0] = 0;
	g_backgroundFit = -1;
	g_backgroundVolume = 100;
}

static bool BackgroundKeyOwned(const char* key) {
	return key && key[0] && !_strnicmp(key, "background_", 11);
}

static void BackgroundSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"background_engine=%d\n"
		"background_random_start=%d\n"
		"background_mp4_advance=%d\n"
		"background_id=%s\n"
		"background_fit=%d\n"
		"background_volume=%d\n",
		g_optBackgroundEngine ? 1 : 0,
		g_optBackgroundRandomStart ? 1 : 0,
		g_optBackgroundMp4Advance,
		g_backgroundId[0] ? g_backgroundId : "@auto",
		g_backgroundFit,
		g_backgroundVolume);
}

static void BackgroundSettingsLoad(const char* key, const char* value) {
	if (!BackgroundKeyOwned(key) || !value) return;
	int v = 0;
	if (!_stricmp(key, "background_engine") && sscanf(value, "%d", &v) == 1) {
		g_optBackgroundEngine = v != 0;
	} else if (!_stricmp(key, "background_random_start") && sscanf(value, "%d", &v) == 1) {
		g_optBackgroundRandomStart = v != 0;
	} else if (!_stricmp(key, "background_mp4_advance") && sscanf(value, "%d", &v) == 1) {
		if (v < SKEETO_BG_MP4_LOOP || v > SKEETO_BG_MP4_RANDOM) v = SKEETO_BG_MP4_SEQUENTIAL;
		g_optBackgroundMp4Advance = v;
	} else if (!_stricmp(key, "background_fit") && sscanf(value, "%d", &v) == 1) {
		g_backgroundFit = (v >= -1 && v <= SKEETO_BG_STRETCH) ? v : -1;
	} else if (!_stricmp(key, "background_volume") && sscanf(value, "%d", &v) == 1) {
		if (v < 0) v = 0;
		if (v > 100) v = 100;
		g_backgroundVolume = v;
	} else if (!_stricmp(key, "background_id")) {
		char trimmed[64]{};
		const char* src = value;
		while (*src == ' ' || *src == '\t') ++src;
		size_t len = strlen(src);
		while (len > 0 && (src[len - 1] == '\r' || src[len - 1] == '\n' || src[len - 1] == ' ' || src[len - 1] == '\t'))
			--len;
		const size_t copyLen = len < sizeof(trimmed) - 1 ? len : sizeof(trimmed) - 1;
		memcpy(trimmed, src, copyLen);
		trimmed[copyLen] = 0;
		if (copyLen == 5 && !_strnicmp(trimmed, "@auto", 5))
			g_backgroundId[0] = 0;
		else {
			memcpy(g_backgroundId, trimmed, copyLen + 1);
		}
	}
}

struct BackgroundSettingsReg {
	BackgroundSettingsReg() {
		SkeetoSettingsRegister({ "background", &BackgroundSettingsSave, &BackgroundSettingsLoad, &BackgroundSettingsResetDefaults });
	}
};
static BackgroundSettingsReg g_backgroundSettingsReg;