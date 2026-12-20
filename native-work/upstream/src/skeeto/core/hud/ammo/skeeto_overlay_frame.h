#pragma once

#include <atomic>
#include <cstdint>
#include <optional>

// Paint publishes this value snapshot. The UI thread renders its copy.
struct HudLayerSnapshot {
	bool HasRoutes() const { return ammoRoute || reloadRoute || fireRoute; }

	int screenW = 0, screenH = 0;
	bool ammoRoute = false, ammoShow = false, ammoPreview = false;
	int ammoOffX = 0, ammoOffY = 0, ammoRadius = 0, ammoThick = 0;
	int ammoClip = -1, ammoMaxClip = 0;
	float ammoA0 = 0.f, ammoA1 = 0.f, ammoFrac = 0.f;
	int ammoR = 255, ammoG = 255, ammoB = 255;
	int cursorColor = 1, reloadColor = 0;
	bool reloadRoute = false, reloadShow = false, reloadPreview = false;
	int reloadOffX = 0, reloadOffY = 0, reloadRadius = 0, reloadThick = 0;
	float reloadFrac = 0.f;
	bool fireRoute = false, fireShow = false, firePreview = false;
	int fireOffX = 0, fireOffY = 0, fireRadius = 0, fireSide = 0;
	bool fireReloading = false;
	bool fireReloadEnabled = false, fireShotEnabled = false;
	float fireReloadFrac = 0.f, fireRemainFrac = 0.f;
};

struct HudLayerSyncRequest {
	std::uint32_t tick;
	bool show;
};

// Paint owns frame assembly and notification pacing.
void HudLayerBeginFrame(bool previewAmmo, bool previewReload, bool previewFire);
void HudOverlaySetAmmoArc(int sw, int sh, int offX, int offY, int radius, int thick,
	float a0, float a1, float frac, int clip, int maxClip,
	int red, int green, int blue, bool preview);
void HudOverlaySetReloadRing(int sw, int sh, int offX, int offY, int radius, int thick,
	float frac, bool preview);
bool HudLayerFireRouted();
void HudLayerSetFireGate(int sw, int sh, bool preview, bool reloading, float frac, float remain);
std::optional<HudLayerSyncRequest> HudLayerPublishFrame(bool allowVisible, const std::atomic_bool& wantShown);

// Read on the UI thread. Boundary callbacks can clear the published frame.
HudLayerSnapshot HudLayerReadFrame();
void HudLayerClearPublishedFrame();
bool HudLayerUiActive(std::memory_order order);
void HudLayerMarkUiInactive();
