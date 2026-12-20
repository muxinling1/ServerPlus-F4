#include "settings/skeeto_cap_hud_settings.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_settings_registry.h"
#include "view/skeeto_xhair_palette.h"

#include <cstdio>

CapHudSettings g_capHudSettings;
static bool g_capHudLoadHadLayoutFont = false;

void CapHudResetPos() {
	const CapHudSettings defaults;
	auto& s = g_capHudSettings;
	s.align = defaults.align;
	s.absolute = defaults.absolute;
	s.offsetX = defaults.offsetX;
	s.offsetY = defaults.offsetY;
}

void CapHudResetSettingsForLoad() {
	const CapHudSettings defaults;
	auto& s = g_capHudSettings;
	CapHudResetPos();
	s.enabled = defaults.enabled;
	s.font = defaults.font;
	for (int& color : s.colors) color = 0;
}

void CapHudSettingsLoadBegin() {
	g_capHudLoadHadLayoutFont = false;
}

void ClampCapHud() {
	auto& s = g_capHudSettings;
	ClampHud6(&s.align, &s.offsetX, &s.offsetY, &s.font, s.absolute);
}

bool CapHudLoadSetting(const char* line, bool& hadLayoutFont) {
	auto& s = g_capHudSettings;
	int v = 0;
	if (sscanf(line, "caphud=%d", &v) == 1) { s.enabled = v != 0; return true; }
	if (sscanf(line, "caphud_abs=%d", &v) == 1) { s.absolute = v != 0; return true; }
	if (sscanf(line, "caphud_align=%d", &v) == 1) { s.align = v; return true; }
	if (sscanf(line, "caphud_offset_x=%d", &v) == 1) { s.offsetX = v; return true; }
	if (sscanf(line, "caphud_offset_y=%d", &v) == 1) { s.offsetY = v; return true; }
	if (sscanf(line, "caphud_font=%d", &v) == 1) { s.font = v; return true; }
	if (sscanf(line, "caphud_scale=%d", &v) == 1) { s.scale = v; return true; }
	if (sscanf(line, "caphud_color_hunter=%d", &v) == 1) { s.colors[0] = v; return true; }
	if (sscanf(line, "caphud_color_jockey=%d", &v) == 1) { s.colors[1] = v; return true; }
	if (sscanf(line, "caphud_color_smoker=%d", &v) == 1) { s.colors[2] = v; return true; }
	if (sscanf(line, "caphud_color_charger=%d", &v) == 1) { s.colors[3] = v; return true; }
	if (sscanf(line, "caphud_layout_font=%d", &v) == 1) { s.layoutFont = v; hadLayoutFont = true; return true; }
	return false;
}

void CapHudFinishSettings(bool hadLayoutFont) {
	auto& s = g_capHudSettings;
	ClampCapHud();
	for (int& color : s.colors)
		if (color < 0 || color > kXhairColorCount) color = 0;
	s.scale = HudClampScale(s.scale);
	if (!hadLayoutFont) s.layoutFont = s.font;
	HudClampFont(&s.layoutFont);
}

void CapHudSaveSettings(FILE* f) {
	fprintf(f,
		"caphud=%d\n"
		"caphud_abs=%d\n"
		"caphud_align=%d\n"
		"caphud_offset_x=%d\n"
		"caphud_offset_y=%d\n"
		"caphud_font=%d\n"
		"caphud_color_hunter=%d\n"
		"caphud_color_jockey=%d\n"
		"caphud_color_smoker=%d\n"
		"caphud_color_charger=%d\n",
		g_capHudSettings.enabled ? 1 : 0,
		g_capHudSettings.absolute ? 1 : 0,
		g_capHudSettings.align,
		g_capHudSettings.offsetX,
		g_capHudSettings.offsetY,
		g_capHudSettings.font,
		g_capHudSettings.colors[0], g_capHudSettings.colors[1], g_capHudSettings.colors[2], g_capHudSettings.colors[3]);
}

void CapHudSaveScale(FILE* f) {
	fprintf(f,
		"caphud_scale=%d\n",
		g_capHudSettings.scale);
}

void CapHudSaveLayoutFont(FILE* f) {
	fprintf(f,
		"caphud_layout_font=%d\n",
		g_capHudSettings.layoutFont);
}

static void CapHudSettingsSave(FILE* f) {
	CapHudSaveSettings(f);
	CapHudSaveScale(f);
	CapHudSaveLayoutFont(f);
}

static void CapHudSettingsLoad(const char* key, const char* value) {
	if (!key || !key[0] || !value) return;
	if (strncmp(key, "caphud", 6) != 0) return;
	char line[128];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	if (CapHudLoadSetting(line, g_capHudLoadHadLayoutFont)) {}
}

void CapHudSettingsLoadEnd() {
	CapHudFinishSettings(g_capHudLoadHadLayoutFont);
}

struct CapHudSettingsReg {
	CapHudSettingsReg() {
		SkeetoSettingsRegister({ "cap_hud", &CapHudSettingsSave, &CapHudSettingsLoad, &CapHudResetSettingsForLoad });
	}
};
static CapHudSettingsReg g_capHudSettingsReg;
