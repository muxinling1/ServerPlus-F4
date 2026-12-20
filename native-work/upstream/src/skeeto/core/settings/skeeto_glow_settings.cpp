#include "settings/skeeto_glow_settings.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

int g_survivorGlowColor[kTeamHudCharMax] = { -1, -1, -1, -1, -1, -1, -1, -1 };
bool g_optSurvivorGlowAlways = false;
int g_survivorGlowBrightnessPct = 100;
int g_survivorGlowBlurPct = 100;

void GlowSettingsResetDefaults() {
	for (int i = 0; i < kTeamHudCharMax; ++i) g_survivorGlowColor[i] = -1;
	for (int i = 0; i < kGlowStateCvarCount; ++i) g_glowStateColor[i] = -1;
	g_optSurvivorGlowAlways = false;
	g_survivorGlowSel = 0;
	g_glowStateSel = 0;
	g_survivorGlowBrightnessPct = 100;
	g_survivorGlowBlurPct = 100;
	g_survivorGlowRenderSel = 0;
}

void GlowSettingsLoadBegin() {}

static int GlowClampColorValue(int v) {
	return (v >= -1 && v <= 0xFFFFFF) ? v : -1;
}

static void GlowSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"survivor_glow_nick=%d\n"
		"survivor_glow_rochelle=%d\n"
		"survivor_glow_coach=%d\n"
		"survivor_glow_ellis=%d\n"
		"survivor_glow_bill=%d\n"
		"survivor_glow_zoey=%d\n"
		"survivor_glow_francis=%d\n"
		"survivor_glow_louis=%d\n"
		"survivor_glow_always=%d\n"
		"survivor_glow_brightness_pct=%d\n"
		"survivor_glow_blur_pct=%d\n"
		"glow_infected_vomit=%d\n"
		"glow_item_near=%d\n"
		"glow_survivor_vomit=%d\n"
		"glow_item_far=%d\n"
		"glow_survivor_critical=%d\n",
		g_survivorGlowColor[0], g_survivorGlowColor[1],
		g_survivorGlowColor[2], g_survivorGlowColor[3],
		g_survivorGlowColor[4], g_survivorGlowColor[5],
		g_survivorGlowColor[6], g_survivorGlowColor[7],
		g_optSurvivorGlowAlways ? 1 : 0,
		g_survivorGlowBrightnessPct, g_survivorGlowBlurPct,
		g_glowStateColor[kGlowInfectedVomit], g_glowStateColor[kGlowItemNear],
		g_glowStateColor[kGlowSurvivorVomit], g_glowStateColor[kGlowItemFar],
		g_glowStateColor[kGlowSurvivorCritical]);
}

static void GlowSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "survivor_glow_nick") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowColor[0] = GlowClampColorValue(v);
	else if (!_stricmp(key, "survivor_glow_rochelle") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowColor[1] = GlowClampColorValue(v);
	else if (!_stricmp(key, "survivor_glow_coach") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowColor[2] = GlowClampColorValue(v);
	else if (!_stricmp(key, "survivor_glow_ellis") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowColor[3] = GlowClampColorValue(v);
	else if (!_stricmp(key, "survivor_glow_bill") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowColor[4] = GlowClampColorValue(v);
	else if (!_stricmp(key, "survivor_glow_zoey") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowColor[5] = GlowClampColorValue(v);
	else if (!_stricmp(key, "survivor_glow_francis") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowColor[6] = GlowClampColorValue(v);
	else if (!_stricmp(key, "survivor_glow_louis") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowColor[7] = GlowClampColorValue(v);
	else if (!_stricmp(key, "survivor_glow_always") && sscanf(value, "%d", &v) == 1)
		g_optSurvivorGlowAlways = v != 0;
	else if (!_stricmp(key, "survivor_glow_brightness_pct") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowBrightnessPct = v;
	else if (!_stricmp(key, "survivor_glow_blur_pct") && sscanf(value, "%d", &v) == 1)
		g_survivorGlowBlurPct = v;
	else if (!_stricmp(key, "glow_infected_vomit") && sscanf(value, "%d", &v) == 1)
		g_glowStateColor[kGlowInfectedVomit] = GlowClampColorValue(v);
	else if (!_stricmp(key, "glow_item_near") && sscanf(value, "%d", &v) == 1)
		g_glowStateColor[kGlowItemNear] = GlowClampColorValue(v);
	else if (!_stricmp(key, "glow_survivor_vomit") && sscanf(value, "%d", &v) == 1)
		g_glowStateColor[kGlowSurvivorVomit] = GlowClampColorValue(v);
	else if (!_stricmp(key, "glow_item_far") && sscanf(value, "%d", &v) == 1)
		g_glowStateColor[kGlowItemFar] = GlowClampColorValue(v);
	else if (!_stricmp(key, "glow_survivor_critical") && sscanf(value, "%d", &v) == 1)
		g_glowStateColor[kGlowSurvivorCritical] = GlowClampColorValue(v);
}

struct GlowSettingsReg {
	GlowSettingsReg() {
		SkeetoSettingsRegister({ "glow", &GlowSettingsSave, &GlowSettingsLoad, &GlowSettingsResetDefaults });
	}
};
static GlowSettingsReg g_glowSettingsReg;