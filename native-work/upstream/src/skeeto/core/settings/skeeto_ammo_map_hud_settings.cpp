#include "settings/skeeto_ammo_map_hud_settings.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/helpers/skeeto_surf_helpers.h"

#include <cstdio>
#include <cstring>

static bool g_ammoMapHadMapLayoutFont = false;
static bool g_ammoMapHadAmmoLayoutFont = false;

struct AmmoGfxLoadState {
	int legacyMode = -1;
	int arcOn = -1, segmentsOn = -1;
	int arcPosition = -1, arcScale = -1, segmentsScale = -1;
	bool explicitStyle = false, explicitPosition = false, explicitScale = false;
};

static AmmoGfxLoadState g_ammoGfxLoad;

static bool AmmoMapHudLoadGfxLine(const char* line, AmmoGfxLoadState& pending) {
	int v = 0;
	if (sscanf(line, "ammo_gfx_style=%d", &v) == 1) {
		g_ammoGfxStyle = v == 2 ? 0 : v;
		pending.explicitStyle = true;
		return true;
	}
	if (sscanf(line, "ammo_gfx_pos=%d", &v) == 1) { g_ammoGfxPos = v; pending.explicitPosition = true; return true; }
	if (sscanf(line, "ammo_gfx_scale=%d", &v) == 1) { g_ammoGfxScale = v; pending.explicitScale = true; return true; }
	if (sscanf(line, "ammo_seg_ox=%d", &v) == 1) { g_ammoSegOffX = v; g_ammoSegAbs = true; return true; }
	if (sscanf(line, "ammo_seg_oy=%d", &v) == 1) { g_ammoSegOffY = v; g_ammoSegAbs = true; return true; }
	if (sscanf(line, "ammo_seg_abs=%d", &v) == 1) { g_ammoSegAbs = v != 0; return true; }
	if (sscanf(line, "ammo_arc_on=%d", &v) == 1) { pending.arcOn = v != 0 ? 1 : 0; return true; }
	if (sscanf(line, "ammo_arc_pos=%d", &v) == 1) { pending.arcPosition = v; return true; }
	if (sscanf(line, "ammo_arc_scale=%d", &v) == 1) { pending.arcScale = v; return true; }
	if (sscanf(line, "ammo_seg_on=%d", &v) == 1) { pending.segmentsOn = v != 0 ? 1 : 0; return true; }
	if (sscanf(line, "ammo_seg_scale=%d", &v) == 1) { pending.segmentsScale = v; return true; }
	if (sscanf(line, "ammo_gfx_mode=%d", &v) == 1) { pending.legacyMode = v; return true; }
	return false;
}

static bool ApplyAmmoGfxMigration(const AmmoGfxLoadState& pending) {
	bool migrated = false;
	if (!pending.explicitStyle) {
		if (pending.legacyMode >= 0) {
			g_ammoGfxStyle = pending.legacyMode == 2 ? 0 : pending.legacyMode;
			migrated = true;
		} else if (pending.segmentsOn == 1) {
			g_ammoGfxStyle = 1;
			migrated = true;
		} else if (pending.arcOn == 1) {
			g_ammoGfxStyle = 0;
			migrated = true;
		}
	}
	if (!pending.explicitPosition) {
		if (pending.arcPosition >= 0) { g_ammoGfxPos = pending.arcPosition; migrated = true; }
	}
	if (!pending.explicitScale) {
		if (g_ammoGfxStyle == 1 && pending.segmentsScale >= 0) { g_ammoGfxScale = pending.segmentsScale; migrated = true; }
		else if (pending.arcScale >= 0) { g_ammoGfxScale = pending.arcScale; migrated = true; }
	}
	return migrated;
}

static bool AmmoMapHudKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_strnicmp(key, "ammohud", 7)) return true;
	if (!_strnicmp(key, "ammo_gfx_", 9)) return true;
	if (!_strnicmp(key, "ammo_seg_", 9)) return true;
	if (!_strnicmp(key, "ammo_arc_", 9)) return true;
	if (!_strnicmp(key, "maphud", 6)) return true;
	if (!_strnicmp(key, "upgradeammo_hud", 15)) return true;
	return false;
}

void AmmoMapHudSettingsLoadBegin() {
	g_ammoMapHadMapLayoutFont = false;
	g_ammoMapHadAmmoLayoutFont = false;
	g_ammoGfxLoad = {};
}

bool AmmoMapHudLoadSetting(const char* line) {
	if (!line) return false;
	int v = 0;
	if (sscanf(line, "maphud_layout_font=%d", &v) == 1) { g_mapHudLayoutFont = v; g_ammoMapHadMapLayoutFont = true; return true; }
	if (sscanf(line, "ammohud_layout_font=%d", &v) == 1) { g_ammoHudLayoutFont = v; g_ammoMapHadAmmoLayoutFont = true; return true; }
	if (sscanf(line, "maphud=%d", &v) == 1) { g_optMapHud = v != 0; return true; }
	if (sscanf(line, "maphud_abs=%d", &v) == 1) { g_mapHudAbs = v != 0; return true; }
	if (sscanf(line, "maphud_align=%d", &v) == 1) { g_mapHudAlign = v; return true; }
	if (sscanf(line, "maphud_offset_x=%d", &v) == 1) { g_mapHudOffX = v; return true; }
	if (sscanf(line, "maphud_offset_y=%d", &v) == 1) { g_mapHudOffY = v; return true; }
	if (sscanf(line, "maphud_font=%d", &v) == 1) { g_mapHudFont = v; return true; }
	if (sscanf(line, "maphud_scale=%d", &v) == 1) { g_mapHudScale = v; return true; }
	if (sscanf(line, "ammohud=%d", &v) == 1) { g_optAmmoHud = v != 0; return true; }
	if (sscanf(line, "ammohud_clip_only=%d", &v) == 1) { g_optAmmoHudClipOnly = v != 0; return true; }
	if (sscanf(line, "ammohud_sec_clip=%d", &v) == 1) { g_optAmmoHudSecClip = v != 0; return true; }
	if (sscanf(line, "ammohud_style=%d", &v) == 1) return true; // removed 2026-09-24
	if (AmmoMapHudLoadGfxLine(line, g_ammoGfxLoad)) return true;
	if (sscanf(line, "ammohud_abs=%d", &v) == 1) { g_ammoHudAbs = v != 0; return true; }
	if (sscanf(line, "ammohud_offset_x=%d", &v) == 1) { g_ammoHudOffX = v; return true; }
	if (sscanf(line, "ammohud_offset_y=%d", &v) == 1) { g_ammoHudOffY = v; return true; }
	if (sscanf(line, "ammohud_font=%d", &v) == 1) { g_ammoHudFont = v; return true; }
	if (sscanf(line, "ammohud_scale=%d", &v) == 1) { g_ammoHudScale = v; return true; }
	if (sscanf(line, "upgradeammo_hud=%d", &v) == 1) { g_optUpgradeAmmoHud = v != 0; return true; }
	if (sscanf(line, "upgradeammo_hud_abs=%d", &v) == 1) { g_upgradeAmmoHudAbs = v != 0; return true; }
	if (sscanf(line, "upgradeammo_hud_align=%d", &v) == 1) { g_upgradeAmmoHudAlign = v; return true; }
	if (sscanf(line, "upgradeammo_hud_offset_x=%d", &v) == 1) { g_upgradeAmmoHudOffX = v; return true; }
	if (sscanf(line, "upgradeammo_hud_offset_y=%d", &v) == 1) { g_upgradeAmmoHudOffY = v; return true; }
	if (sscanf(line, "upgradeammo_hud_scale=%d", &v) == 1) { g_upgradeAmmoHudScale = v; return true; }
	return false;
}

bool AmmoMapHudSettingsLoadEnd() {
	if (!g_ammoMapHadMapLayoutFont) g_mapHudLayoutFont = g_mapHudFont;
	if (!g_ammoMapHadAmmoLayoutFont) g_ammoHudLayoutFont = g_ammoHudFont;
	HudClampFont(&g_mapHudLayoutFont);
	HudClampFont(&g_ammoHudLayoutFont);
	return ApplyAmmoGfxMigration(g_ammoGfxLoad);
}

static void AmmoMapHudSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"ammohud=%d\n"
		"ammohud_clip_only=%d\n"
		"ammohud_sec_clip=%d\n"
		"ammohud_abs=%d\n"
		"ammo_gfx_style=%d\n"
		"ammo_gfx_pos=%d\n"
		"ammo_gfx_scale=%d\n"
		"ammo_seg_ox=%d\n"
		"ammo_seg_oy=%d\n"
		"ammo_seg_abs=%d\n"
		"ammohud_offset_x=%d\n"
		"ammohud_offset_y=%d\n"
		"ammohud_font=%d\n"
		"maphud=%d\n"
		"maphud_abs=%d\n"
		"maphud_align=%d\n"
		"maphud_offset_x=%d\n"
		"maphud_offset_y=%d\n"
		"maphud_font=%d\n"
		"ammohud_scale=%d\n"
		"maphud_scale=%d\n"
		"maphud_layout_font=%d\n"
		"ammohud_layout_font=%d\n",
		g_optAmmoHud ? 1 : 0,
		g_optAmmoHudClipOnly ? 1 : 0,
		g_optAmmoHudSecClip ? 1 : 0,
		g_ammoHudAbs ? 1 : 0,
		g_ammoGfxStyle,
		g_ammoGfxPos,
		g_ammoGfxScale,
		g_ammoSegOffX,
		g_ammoSegOffY,
		g_ammoSegAbs ? 1 : 0,
		g_ammoHudOffX,
		g_ammoHudOffY,
		g_ammoHudFont,
		g_optMapHud ? 1 : 0,
		g_mapHudAbs ? 1 : 0,
		g_mapHudAlign,
		g_mapHudOffX,
		g_mapHudOffY,
		g_mapHudFont,
		g_ammoHudScale,
		g_mapHudScale,
		g_mapHudLayoutFont,
		g_ammoHudLayoutFont);
	fprintf(f,
		"upgradeammo_hud=%d\n"
		"upgradeammo_hud_abs=%d\n"
		"upgradeammo_hud_align=%d\n"
		"upgradeammo_hud_offset_x=%d\n"
		"upgradeammo_hud_offset_y=%d\n"
		"upgradeammo_hud_scale=%d\n",
		g_optUpgradeAmmoHud ? 1 : 0,
		g_upgradeAmmoHudAbs ? 1 : 0,
		g_upgradeAmmoHudAlign,
		g_upgradeAmmoHudOffX,
		g_upgradeAmmoHudOffY,
		g_upgradeAmmoHudScale);
}

static void AmmoMapHudSettingsLoad(const char* key, const char* value) {
	if (!AmmoMapHudKeyOwned(key) || !value) return;
	char line[128];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	AmmoMapHudLoadSetting(line);
}

void AmmoMapHudSettingsResetDefaults() {
	g_optMapHud = false;
	g_mapHudAlign = 4;
	g_mapHudAbs = false;
	g_mapHudOffX = 0;
	g_mapHudOffY = 8;
	g_mapHudFont = 22;
	g_optAmmoHud = false;
	g_optAmmoHudClipOnly = false;
	g_optAmmoHudSecClip = false;
	g_ammoGfxStyle = 0;
	g_ammoGfxPos = 3;
	g_ammoGfxScale = 100;
	g_ammoSegAbs = false;
	g_ammoSegOffX = 0;
	g_ammoSegOffY = 0;
	g_ammoHudFont = 36;
	AmmoHudResetPos();
	g_optUpgradeAmmoHud = false;
	UpgradeAmmoHudResetPos();
	g_upgradeAmmoHudScale = 100;
}

struct AmmoMapHudSettingsReg {
	AmmoMapHudSettingsReg() {
		SkeetoSettingsRegister({ "ammo_map_hud", &AmmoMapHudSettingsSave, &AmmoMapHudSettingsLoad, &AmmoMapHudSettingsResetDefaults });
	}
};
static AmmoMapHudSettingsReg g_ammoMapHudSettingsReg;