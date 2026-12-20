#pragma once

#include <cstdio>

inline constexpr int kOverlayHudOffsetLimit = 4096;
inline constexpr int kOverlayHudSideCount = 4;
inline constexpr int kOverlayHudColorCount = 6;

struct OverlayHudSizeRange {
	int minimum, maximum, step;
};
inline constexpr OverlayHudSizeRange kOverlayHudAmmoSize{50, 200, 10};
inline constexpr OverlayHudSizeRange kOverlayHudRingSize{28, 180, 4};

struct AmmoArcOverlaySettings {
	bool enabled = false;
	int offsetX = 0, offsetY = 0;
	int scale = 100;
	int side = 3;
	bool showText = false;
	int cursorColor = 1;
	void ResetPlacement();
};

struct ReloadRingOverlaySettings {
	bool enabled = false;
	int offsetX = 0, offsetY = 0;
	int size = 44;
	bool hideCrosshair = true;
	int color = 0;
	void ResetPlacement();
};

struct FireGateOverlaySettings {
	bool enabled = false;
	int offsetX = 0, offsetY = 0;
	int size = 56;
	int side = 0;
	bool showReload = true, showFire = true;
	bool HasChannels() const { return showReload || showFire; }
	bool Wanted() const { return enabled && HasChannels(); }
	void ResetPlacement();
};

struct OverlayHudSettings {
	AmmoArcOverlaySettings ammo;
	ReloadRingOverlaySettings reload;
	FireGateOverlaySettings fire;
	bool AnyEnabled() const { return ammo.enabled || reload.enabled || fire.Wanted(); }
};

struct OverlayHudLoadState {
	bool sawAmmoOffsetX = false;
	bool sawAmmoSide = false;
};

extern OverlayHudSettings g_overlayHudSettings;

void OverlayHudResetSettings();
void OverlayHudSettingsLoadBegin();
bool OverlayHudSettingsLoadEnd();
bool OverlayHudLoadSetting(const char* line, OverlayHudLoadState& pending);
bool OverlayHudMigrateAmmoAnchor(const OverlayHudLoadState& pending);
void OverlayHudClampSettings();
void OverlayHudSaveSettings(FILE* f);
