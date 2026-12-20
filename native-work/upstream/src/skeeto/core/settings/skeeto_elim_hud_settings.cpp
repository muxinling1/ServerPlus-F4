#include "settings/skeeto_elim_hud_settings.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"

#include <cstdio>
#include <cstring>

bool g_optElim = false;
bool g_optSpeed = false;
bool g_optTimer = false;

bool g_elimTexture = false;
int g_elimMode = 0;
int g_elimAlign = 0;
bool g_elimAbs = false;
int g_elimOffX = 16;
int g_elimOffY = 16;
int g_elimFont = 22;
int g_elimScale = 100;
int g_elimLayoutFont = 22;
int g_elimLang = 2;
int g_elimCompact = 0;
int g_elimShow = kElimShowAll;
int g_elimNumStyle = 0;
int g_elimTankMode = 0;

int g_speedAlign = 5;
bool g_speedAbs = false;
int g_speedOffX = 0;
int g_speedOffY = 48;
int g_speedFont = 36;
int g_speedScale = 100;
bool g_speedTexture = false;
int g_speedLayoutFont = 36;

int g_timerAlign = 4;
bool g_timerAbs = false;
int g_timerOffX = 0;
int g_timerOffY = 10;
int g_timerFont = 28;
int g_timerScale = 100;
bool g_timerTexture = false;
int g_timerLayoutFont = 28;

static bool g_elimHudHadKeys = false;
static bool g_elimHudHadShow = false;
static bool g_elimHudSawLayoutFont = false;
static bool g_speedHudSawLayoutFont = false;
static bool g_timerHudSawLayoutFont = false;

void ElimApplyPreset(bool compact) {
	g_elimCompact = compact ? 1 : 0;
	g_elimShow = g_elimCompact ? kElimShowCompact : kElimShowAll;
}

void ClampElimHud() {
	if (g_elimMode < 0) g_elimMode = 0;
	if (g_elimMode > 3) g_elimMode = 3;
	if (g_elimAlign < 0) g_elimAlign = 0;
	if (g_elimAlign > 3) g_elimAlign = 3;
	ClampHudAbsCoord(g_elimAbs, &g_elimOffX, &g_elimOffY, 0, 600);
	if (g_elimFont < kElimFontMin) g_elimFont = kElimFontMin;
	if (g_elimFont > kElimFontMax) g_elimFont = kElimFontMax;
	g_elimLang = UiNormalizeHudLanguage(g_elimLang);
	g_elimShow &= kElimShowAll;
	if (g_elimShow == kElimShowCompact) g_elimCompact = 1;
	else if (g_elimShow == kElimShowAll) g_elimCompact = 0;
	if (g_elimNumStyle < 0) g_elimNumStyle = 0;
	if (g_elimNumStyle > 2) g_elimNumStyle = 2;
	if (g_elimTankMode < 0) g_elimTankMode = 0;
	if (g_elimTankMode > 1) g_elimTankMode = 1;
}

void ClampSpeedHud() {
	ClampHud6(&g_speedAlign, &g_speedOffX, &g_speedOffY, &g_speedFont, g_speedAbs);
}

void ClampTimerHud() {
	ClampHud6(&g_timerAlign, &g_timerOffX, &g_timerOffY, &g_timerFont, g_timerAbs);
}

void ElimHudSettingsResetDefaults() {
	g_optElim = false;
	g_elimTexture = false;
	g_elimMode = 0;
	g_elimAlign = 0;
	g_elimAbs = false;
	g_elimOffX = 16;
	g_elimOffY = 16;
	g_elimFont = 22;
	g_elimLang = 2;
	g_elimCompact = 0;
	g_elimShow = kElimShowAll;
	g_elimNumStyle = 0;
	g_elimTankMode = 0;
	g_elimScale = 100;
	g_elimLayoutFont = 22;
	g_optSpeed = false;
	g_speedAlign = 5;
	g_speedAbs = false;
	g_speedOffX = 0;
	g_speedOffY = 48;
	g_speedFont = 36;
	g_speedScale = 100;
	g_speedTexture = false;
	g_speedLayoutFont = 36;
	g_optTimer = false;
	g_timerAlign = 4;
	g_timerAbs = false;
	g_timerOffX = 0;
	g_timerOffY = 10;
	g_timerFont = 28;
	g_timerScale = 100;
	g_timerTexture = false;
	g_timerLayoutFont = 28;
}

void ElimHudSettingsLoadBegin() {
	g_elimHudHadKeys = false;
	g_elimHudHadShow = false;
	g_elimHudSawLayoutFont = false;
	g_speedHudSawLayoutFont = false;
	g_timerHudSawLayoutFont = false;
}

bool ElimHudSettingsNeedsSaveRewrite() {
	return !g_elimHudHadKeys || !g_elimHudHadShow;
}

void ElimHudSettingsLoadEnd() {
	if (!g_elimHudHadShow) {
		ElimApplyPreset(g_elimCompact != 0);
		if (g_elimFont == 28) g_elimFont = 22;
	} else if (g_elimShow == kElimShowLegacyFull) {
		g_elimShow = kElimShowAll;
	}
	ClampElimHud();
	ClampSpeedHud();
	ClampTimerHud();
	g_elimScale = HudClampScale(g_elimScale);
	g_speedScale = HudClampScale(g_speedScale);
	g_timerScale = HudClampScale(g_timerScale);
	if (!g_elimHudSawLayoutFont) g_elimLayoutFont = g_elimFont;
	if (!g_speedHudSawLayoutFont) g_speedLayoutFont = g_speedFont;
	if (!g_timerHudSawLayoutFont) g_timerLayoutFont = g_timerFont;
	HudClampFont(&g_elimLayoutFont);
	HudClampFont(&g_speedLayoutFont);
	HudClampFont(&g_timerLayoutFont);
}

static void ElimHudSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"elim=%d\n"
		"elim_mode=%d\n"
		"elim_align=%d\n"
		"elim_abs=%d\n"
		"elim_offset_x=%d\n"
		"elim_offset_y=%d\n"
		"elim_font=%d\n"
		"elim_lang=%d\n"
		"elim_compact=%d\n"
		"elim_show=%d\n"
		"elim_num_style=%d\n"
		"elim_tank_mode=%d\n"
		"elim_scale=%d\n"
		"elim_layout_font=%d\n"
		"elim_texture=%d\n",
		g_optElim ? 1 : 0,
		g_elimMode,
		g_elimAlign,
		g_elimAbs ? 1 : 0,
		g_elimOffX,
		g_elimOffY,
		g_elimFont,
		g_elimLang,
		g_elimCompact,
		g_elimShow,
		g_elimNumStyle,
		g_elimTankMode,
		g_elimScale,
		g_elimLayoutFont, g_elimTexture ? 1 : 0);
	fprintf(f,
		"speed=%d\n"
		"speed_align=%d\n"
		"speed_abs=%d\n"
		"speed_offset_x=%d\n"
		"speed_offset_y=%d\n"
		"speed_font=%d\n"
		"speed_scale=%d\n"
		"speed_layout_font=%d\nspeed_texture=%d\n",
		g_optSpeed ? 1 : 0,
		g_speedAlign,
		g_speedAbs ? 1 : 0,
		g_speedOffX,
		g_speedOffY,
		g_speedFont,
		g_speedScale,
		g_speedLayoutFont, g_speedTexture ? 1 : 0);
	fprintf(f,
		"timer=%d\n"
		"timer_align=%d\n"
		"timer_abs=%d\n"
		"timer_offset_x=%d\n"
		"timer_offset_y=%d\n"
		"timer_font=%d\n"
		"timer_scale=%d\n"
		"timer_layout_font=%d\ntimer_texture=%d\n",
		g_optTimer ? 1 : 0,
		g_timerAlign,
		g_timerAbs ? 1 : 0,
		g_timerOffX,
		g_timerOffY,
		g_timerFont,
		g_timerScale,
		g_timerLayoutFont, g_timerTexture ? 1 : 0);
}

static void ElimHudSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "elim") && sscanf(value, "%d", &v) == 1) {
		g_optElim = v != 0;
		g_elimHudHadKeys = true;
	} else if (!_stricmp(key, "elim_texture") && sscanf(value, "%d", &v) == 1) {
		g_elimTexture = v != 0;
	} else if (!_stricmp(key, "elim_mode") && sscanf(value, "%d", &v) == 1) {
		g_elimMode = v;
		g_elimHudHadKeys = true;
	} else if (!_stricmp(key, "elim_align") && sscanf(value, "%d", &v) == 1) {
		g_elimAlign = v;
		g_elimHudHadKeys = true;
	} else if (!_stricmp(key, "elim_abs") && sscanf(value, "%d", &v) == 1) {
		g_elimAbs = v != 0;
	} else if (!_stricmp(key, "elim_offset_x") && sscanf(value, "%d", &v) == 1) {
		g_elimOffX = v;
		g_elimHudHadKeys = true;
	} else if (!_stricmp(key, "elim_offset_y") && sscanf(value, "%d", &v) == 1) {
		g_elimOffY = v;
		g_elimHudHadKeys = true;
	} else if (!_stricmp(key, "elim_font") && sscanf(value, "%d", &v) == 1) {
		g_elimFont = v;
		g_elimHudHadKeys = true;
	} else if (!_stricmp(key, "elim_scale") && sscanf(value, "%d", &v) == 1) {
		g_elimScale = v;
	} else if (!_stricmp(key, "elim_lang") && sscanf(value, "%d", &v) == 1) {
		g_elimLang = v;
		g_elimHudHadKeys = true;
	} else if (!_stricmp(key, "elim_compact") && sscanf(value, "%d", &v) == 1) {
		g_elimCompact = v;
		g_elimHudHadKeys = true;
	} else if (!_stricmp(key, "elim_show") && sscanf(value, "%d", &v) == 1) {
		g_elimShow = v;
		g_elimHudHadKeys = true;
		g_elimHudHadShow = true;
	} else if (!_stricmp(key, "elim_num_style") && sscanf(value, "%d", &v) == 1) {
		g_elimNumStyle = v;
	} else if (!_stricmp(key, "elim_tank_mode") && sscanf(value, "%d", &v) == 1) {
		g_elimTankMode = v;
	} else if (!_stricmp(key, "elim_layout_font") && sscanf(value, "%d", &v) == 1) {
		g_elimLayoutFont = v;
		g_elimHudSawLayoutFont = true;
	} else if (!_stricmp(key, "speed") && sscanf(value, "%d", &v) == 1) {
		g_optSpeed = v != 0;
	} else if (!_stricmp(key, "speed_align") && sscanf(value, "%d", &v) == 1) {
		g_speedAlign = v;
	} else if (!_stricmp(key, "speed_abs") && sscanf(value, "%d", &v) == 1) {
		g_speedAbs = v != 0;
	} else if (!_stricmp(key, "speed_offset_x") && sscanf(value, "%d", &v) == 1) {
		g_speedOffX = v;
	} else if (!_stricmp(key, "speed_offset_y") && sscanf(value, "%d", &v) == 1) {
		g_speedOffY = v;
	} else if (!_stricmp(key, "speed_font") && sscanf(value, "%d", &v) == 1) {
		g_speedFont = v;
	} else if (!_stricmp(key, "speed_texture") && sscanf(value, "%d", &v) == 1) {
		g_speedTexture = v != 0;
	} else if (!_stricmp(key, "speed_scale") && sscanf(value, "%d", &v) == 1) {
		g_speedScale = v;
	} else if (!_stricmp(key, "speed_layout_font") && sscanf(value, "%d", &v) == 1) {
		g_speedLayoutFont = v;
		g_speedHudSawLayoutFont = true;
	} else if (!_stricmp(key, "timer") && sscanf(value, "%d", &v) == 1) {
		g_optTimer = v != 0;
	} else if (!_stricmp(key, "timer_align") && sscanf(value, "%d", &v) == 1) {
		g_timerAlign = v;
	} else if (!_stricmp(key, "timer_abs") && sscanf(value, "%d", &v) == 1) {
		g_timerAbs = v != 0;
	} else if (!_stricmp(key, "timer_offset_x") && sscanf(value, "%d", &v) == 1) {
		g_timerOffX = v;
	} else if (!_stricmp(key, "timer_offset_y") && sscanf(value, "%d", &v) == 1) {
		g_timerOffY = v;
	} else if (!_stricmp(key, "timer_font") && sscanf(value, "%d", &v) == 1) {
		g_timerFont = v;
	} else if (!_stricmp(key, "timer_texture") && sscanf(value, "%d", &v) == 1) {
		g_timerTexture = v != 0;
	} else if (!_stricmp(key, "timer_scale") && sscanf(value, "%d", &v) == 1) {
		g_timerScale = v;
	} else if (!_stricmp(key, "timer_layout_font") && sscanf(value, "%d", &v) == 1) {
		g_timerLayoutFont = v;
		g_timerHudSawLayoutFont = true;
	}
}

struct ElimHudSettingsReg {
	ElimHudSettingsReg() {
		SkeetoSettingsRegister({ "elim_speed_timer_hud", &ElimHudSettingsSave, &ElimHudSettingsLoad, &ElimHudSettingsResetDefaults });
	}
};
static ElimHudSettingsReg g_elimHudSettingsReg;
