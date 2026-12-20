#include "settings/skeeto_overlay_hud_settings.h"

#include "settings/skeeto_settings_registry.h"

#include <algorithm>
#include <cstdio>

OverlayHudSettings g_overlayHudSettings;
static OverlayHudLoadState g_overlayHudLoadPending{};

void AmmoArcOverlaySettings::ResetPlacement() {
	const AmmoArcOverlaySettings defaults;
	offsetX = defaults.offsetX;
	offsetY = defaults.offsetY;
	scale = defaults.scale;
	side = defaults.side;
}

void ReloadRingOverlaySettings::ResetPlacement() {
	const ReloadRingOverlaySettings defaults;
	offsetX = defaults.offsetX;
	offsetY = defaults.offsetY;
	size = defaults.size;
}

void FireGateOverlaySettings::ResetPlacement() {
	const FireGateOverlaySettings defaults;
	offsetX = defaults.offsetX;
	offsetY = defaults.offsetY;
	size = defaults.size;
	side = defaults.side;
}

void OverlayHudResetSettings() {
	g_overlayHudSettings = {};
}

void OverlayHudSettingsLoadBegin() {
	g_overlayHudLoadPending = {};
}

bool OverlayHudLoadSetting(const char* line, OverlayHudLoadState& pending) {
	auto& ammo = g_overlayHudSettings.ammo;
	auto& reload = g_overlayHudSettings.reload;
	auto& fire = g_overlayHudSettings.fire;
	int v;
	if (sscanf(line, "ammo_arc_overlay=%d", &v) == 1) { ammo.enabled = v != 0; return true; }
	if (sscanf(line, "ammo_arc_overlay_ox=%d", &v) == 1) { ammo.offsetX = v; pending.sawAmmoOffsetX = true; return true; }
	if (sscanf(line, "ammo_arc_overlay_oy=%d", &v) == 1) { ammo.offsetY = v; return true; }
	if (sscanf(line, "ammo_arc_overlay_scale=%d", &v) == 1) { ammo.scale = v; return true; }
	if (sscanf(line, "ammo_arc_overlay_side=%d", &v) == 1) { ammo.side = v; pending.sawAmmoSide = true; return true; }
	if (sscanf(line, "ammo_arc_overlay_text=%d", &v) == 1) { ammo.showText = v != 0; return true; }
	if (sscanf(line, "ammo_arc_overlay_cursor_color=%d", &v) == 1) { ammo.cursorColor = v; return true; }

	if (sscanf(line, "reload_ring_overlay_color=%d", &v) == 1) { reload.color = v; return true; }
	if (sscanf(line, "reload_ring_overlay_hide_xhair=%d", &v) == 1) { reload.hideCrosshair = v != 0; return true; }
	if (sscanf(line, "reload_ring_overlay=%d", &v) == 1) { reload.enabled = v != 0; return true; }
	if (sscanf(line, "reload_ring_overlay_ox=%d", &v) == 1) { reload.offsetX = v; return true; }
	if (sscanf(line, "reload_ring_overlay_oy=%d", &v) == 1) { reload.offsetY = v; return true; }
	if (sscanf(line, "reload_ring_overlay_size=%d", &v) == 1) { reload.size = v; return true; }

	if (sscanf(line, "fire_gate_overlay_reload=%d", &v) == 1) { fire.showReload = v != 0; return true; }
	if (sscanf(line, "fire_gate_overlay_fire=%d", &v) == 1) { fire.showFire = v != 0; return true; }
	if (sscanf(line, "fire_gate_overlay=%d", &v) == 1) { fire.enabled = v != 0; return true; }
	if (sscanf(line, "fire_gate_overlay_ox=%d", &v) == 1) { fire.offsetX = v; return true; }
	if (sscanf(line, "fire_gate_overlay_oy=%d", &v) == 1) { fire.offsetY = v; return true; }
	if (sscanf(line, "fire_gate_overlay_size=%d", &v) == 1) { fire.size = v; return true; }
	if (sscanf(line, "fire_gate_overlay_side=%d", &v) == 1) { fire.side = v; return true; }

	return false;
}

bool OverlayHudMigrateAmmoAnchor(const OverlayHudLoadState& pending) {
	// Before four-way positioning, X stored the circle's absolute crosshair offset.
	// The new layout adds its 76px side anchor, so remove that anchor once for
	// released configs that have the old X key but no side key.
	if (pending.sawAmmoOffsetX && !pending.sawAmmoSide) {
		g_overlayHudSettings.ammo.offsetX = std::clamp(g_overlayHudSettings.ammo.offsetX, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
		g_overlayHudSettings.ammo.offsetX = std::clamp(g_overlayHudSettings.ammo.offsetX - 76, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
		g_overlayHudSettings.ammo.side = AmmoArcOverlaySettings{}.side;
		return true;
	}
	return false;
}

void OverlayHudClampSettings() {
	auto& ammo = g_overlayHudSettings.ammo;
	auto& reload = g_overlayHudSettings.reload;
	auto& fire = g_overlayHudSettings.fire;
	ammo.offsetX = std::clamp(ammo.offsetX, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	ammo.offsetY = std::clamp(ammo.offsetY, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	ammo.scale = std::clamp(ammo.scale, kOverlayHudAmmoSize.minimum, kOverlayHudAmmoSize.maximum);
	ammo.side = std::clamp(ammo.side, 0, kOverlayHudSideCount - 1);
	reload.offsetX = std::clamp(reload.offsetX, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	reload.offsetY = std::clamp(reload.offsetY, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	reload.size = std::clamp(reload.size, kOverlayHudRingSize.minimum, kOverlayHudRingSize.maximum);
	fire.offsetX = std::clamp(fire.offsetX, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	fire.offsetY = std::clamp(fire.offsetY, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	fire.size = std::clamp(fire.size, kOverlayHudRingSize.minimum, kOverlayHudRingSize.maximum);
	fire.side = std::clamp(fire.side, 0, kOverlayHudSideCount - 1);
	ammo.cursorColor = std::clamp(ammo.cursorColor, 0, kOverlayHudColorCount - 1);
	reload.color = std::clamp(reload.color, 0, kOverlayHudColorCount - 1);
}

void OverlayHudSaveSettings(FILE* f) {
	const auto& ammo = g_overlayHudSettings.ammo;
	const auto& reload = g_overlayHudSettings.reload;
	const auto& fire = g_overlayHudSettings.fire;
	fprintf(f,
		"ammo_arc_overlay=%d\nammo_arc_overlay_ox=%d\nammo_arc_overlay_oy=%d\nammo_arc_overlay_scale=%d\n"
		"reload_ring_overlay=%d\nreload_ring_overlay_ox=%d\nreload_ring_overlay_oy=%d\nreload_ring_overlay_size=%d\n",
		ammo.enabled ? 1 : 0, ammo.offsetX, ammo.offsetY, ammo.scale,
		reload.enabled ? 1 : 0, reload.offsetX, reload.offsetY, reload.size);
	fprintf(f, "ammo_arc_overlay_text=%d\nammo_arc_overlay_side=%d\n", ammo.showText ? 1 : 0, ammo.side);
	fprintf(f, "reload_ring_overlay_hide_xhair=%d\n", reload.hideCrosshair ? 1 : 0);
	fprintf(f, "ammo_arc_overlay_cursor_color=%d\nreload_ring_overlay_color=%d\n", ammo.cursorColor, reload.color);
	fprintf(f, "fire_gate_overlay=%d\nfire_gate_overlay_ox=%d\nfire_gate_overlay_oy=%d\nfire_gate_overlay_size=%d\nfire_gate_overlay_side=%d\n",
		fire.enabled ? 1 : 0, fire.offsetX, fire.offsetY, fire.size, fire.side);
	fprintf(f, "fire_gate_overlay_reload=%d\nfire_gate_overlay_fire=%d\n",
		fire.showReload, fire.showFire);
}

static void OverlayHudSettingsLoad(const char* key, const char* value) {
	if (!key || !key[0] || !value) return;
	if (strncmp(key, "ammo_arc_overlay", 16) != 0 && strncmp(key, "reload_ring_overlay", 19) != 0
		&& strncmp(key, "fire_gate_overlay", 17) != 0)
		return;
	char line[192];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	OverlayHudLoadSetting(line, g_overlayHudLoadPending);
}

bool OverlayHudSettingsLoadEnd() {
	return OverlayHudMigrateAmmoAnchor(g_overlayHudLoadPending);
}

struct OverlayHudSettingsReg {
	OverlayHudSettingsReg() {
		SkeetoSettingsRegister({ "overlay_hud", &OverlayHudSaveSettings, &OverlayHudSettingsLoad, &OverlayHudResetSettings });
	}
};
static OverlayHudSettingsReg g_overlayHudSettingsReg;
