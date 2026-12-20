#include "hud/ammo/skeeto_overlay_frame.h"
#include "settings/skeeto_overlay_hud_settings.h"

#include <Windows.h>

static SRWLOCK g_hudLayerStateLock = SRWLOCK_INIT;
static HudLayerSnapshot g_hudLayerBuilding{}; // Paint thread only
static HudLayerSnapshot g_hudLayerPublished{};
static std::atomic_bool g_hudLayerUiActive{ false };
static DWORD g_hudLayerLastAnimPostAt = 0; // Paint thread only; cap animated layer updates below 60 Hz

static bool HudLayerSnapshotEqual(const HudLayerSnapshot& a, const HudLayerSnapshot& b) {
	return a.screenW == b.screenW && a.screenH == b.screenH
		&& a.cursorColor == b.cursorColor && a.reloadColor == b.reloadColor
		&& a.ammoRoute == b.ammoRoute && a.ammoShow == b.ammoShow && a.ammoPreview == b.ammoPreview
		&& a.ammoOffX == b.ammoOffX && a.ammoOffY == b.ammoOffY
		&& a.ammoRadius == b.ammoRadius && a.ammoThick == b.ammoThick
		&& a.ammoA0 == b.ammoA0 && a.ammoA1 == b.ammoA1 && a.ammoFrac == b.ammoFrac
		&& a.ammoClip == b.ammoClip && a.ammoMaxClip == b.ammoMaxClip
		&& a.ammoR == b.ammoR && a.ammoG == b.ammoG && a.ammoB == b.ammoB
		&& a.reloadRoute == b.reloadRoute && a.reloadShow == b.reloadShow
		&& a.reloadPreview == b.reloadPreview && a.reloadOffX == b.reloadOffX
		&& a.reloadOffY == b.reloadOffY && a.reloadRadius == b.reloadRadius
		&& a.reloadThick == b.reloadThick && a.reloadFrac == b.reloadFrac
		&& a.fireRoute == b.fireRoute && a.fireShow == b.fireShow && a.firePreview == b.firePreview
		&& a.fireOffX == b.fireOffX && a.fireOffY == b.fireOffY && a.fireRadius == b.fireRadius
		&& a.fireSide == b.fireSide && a.fireReloading == b.fireReloading
		&& a.fireReloadEnabled == b.fireReloadEnabled && a.fireShotEnabled == b.fireShotEnabled
		&& a.fireReloadFrac == b.fireReloadFrac && a.fireRemainFrac == b.fireRemainFrac;
}

static bool HudLayerOnlyReloadProgressChanged(const HudLayerSnapshot& a, const HudLayerSnapshot& b) {
	if (a.reloadFrac == b.reloadFrac && a.fireReloadFrac == b.fireReloadFrac && a.fireRemainFrac == b.fireRemainFrac) return false;
	HudLayerSnapshot x = a, y = b;
	x.reloadFrac = y.reloadFrac = 0.f;
	x.fireReloadFrac = y.fireReloadFrac = x.fireRemainFrac = y.fireRemainFrac = 0.f;
	return HudLayerSnapshotEqual(x, y);
}

void HudLayerBeginFrame(bool previewAmmo, bool previewReload, bool previewFire) {
	g_hudLayerBuilding = HudLayerSnapshot{};
	g_hudLayerBuilding.cursorColor = g_overlayHudSettings.ammo.cursorColor;
	g_hudLayerBuilding.reloadColor = g_overlayHudSettings.reload.color;
	g_hudLayerBuilding.ammoRoute = g_overlayHudSettings.ammo.enabled || previewAmmo;
	g_hudLayerBuilding.reloadRoute = g_overlayHudSettings.reload.enabled || previewReload;
	g_hudLayerBuilding.fireRoute = g_overlayHudSettings.fire.Wanted() || previewFire;
}

void HudOverlaySetAmmoArc(int sw, int sh, int offX, int offY, int radius, int thick,
	float a0, float a1, float frac, int clip, int maxClip,
	int red, int green, int blue, bool preview) {
	if (!g_hudLayerBuilding.ammoRoute || sw < 1 || sh < 1 || radius < 4) return;
	if (radius > 512) radius = 512;
	if (thick < 1) thick = 1;
	if (thick > 64) thick = 64;
	if (frac < 0.f) frac = 0.f;
	if (frac > 1.f) frac = 1.f;
	g_hudLayerBuilding.screenW = sw;
	g_hudLayerBuilding.screenH = sh;
	g_hudLayerBuilding.ammoShow = true;
	g_hudLayerBuilding.ammoPreview = preview;
	g_hudLayerBuilding.ammoOffX = offX;
	g_hudLayerBuilding.ammoOffY = offY;
	g_hudLayerBuilding.ammoRadius = radius;
	g_hudLayerBuilding.ammoThick = thick;
	g_hudLayerBuilding.ammoA0 = a0;
	g_hudLayerBuilding.ammoA1 = a1;
	g_hudLayerBuilding.ammoFrac = frac;
	g_hudLayerBuilding.ammoClip = g_overlayHudSettings.ammo.showText ? clip : -1;
	g_hudLayerBuilding.ammoMaxClip = g_overlayHudSettings.ammo.showText ? maxClip : 0;
	g_hudLayerBuilding.ammoR = red < 0 ? 0 : (red > 255 ? 255 : red);
	g_hudLayerBuilding.ammoG = green < 0 ? 0 : (green > 255 ? 255 : green);
	g_hudLayerBuilding.ammoB = blue < 0 ? 0 : (blue > 255 ? 255 : blue);
}

void HudOverlaySetReloadRing(int sw, int sh, int offX, int offY, int radius, int thick,
	float frac, bool preview) {
	if (!g_hudLayerBuilding.reloadRoute || sw < 1 || sh < 1 || radius < 4) return;
	if (radius > 512) radius = 512;
	if (thick < 1) thick = 1;
	if (thick > 64) thick = 64;
	if (frac < 0.f) frac = 0.f;
	if (frac > 1.f) frac = 1.f;
	g_hudLayerBuilding.screenW = sw;
	g_hudLayerBuilding.screenH = sh;
	g_hudLayerBuilding.reloadShow = true;
	g_hudLayerBuilding.reloadPreview = preview;
	g_hudLayerBuilding.reloadOffX = offX;
	g_hudLayerBuilding.reloadOffY = offY;
	g_hudLayerBuilding.reloadRadius = radius;
	g_hudLayerBuilding.reloadThick = thick;
	g_hudLayerBuilding.reloadFrac = frac;
}

bool HudLayerFireRouted() {
	return g_hudLayerBuilding.fireRoute;
}

void HudLayerSetFireGate(int sw, int sh, bool preview, bool reloading, float frac, float remain) {
	auto& f = g_hudLayerBuilding;
	f.screenW = sw; f.screenH = sh;
	f.fireShow = true; f.firePreview = preview;
	f.fireOffX = g_overlayHudSettings.fire.offsetX; f.fireOffY = g_overlayHudSettings.fire.offsetY;
	f.fireRadius = g_overlayHudSettings.fire.size; f.fireSide = g_overlayHudSettings.fire.side;
	f.fireReloading = reloading;
	f.fireReloadEnabled = g_overlayHudSettings.fire.showReload;
	f.fireShotEnabled = g_overlayHudSettings.fire.showFire;
	f.fireReloadFrac = frac < 0.f ? 0.f : frac > 1.f ? 1.f : frac;
	f.fireRemainFrac = remain <= .04f ? 0.f : remain >= .85f ? 1.f : remain / .85f;
}

std::optional<HudLayerSyncRequest> HudLayerPublishFrame(bool allowVisible, const std::atomic_bool& wantShown) {
	HudLayerSnapshot next = g_hudLayerBuilding;
	if (!allowVisible || !wantShown.load(std::memory_order_acquire)) {
		next.ammoShow = false;
		next.reloadShow = false;
		next.fireShow = false;
	}
	if (!next.ammoRoute) next.ammoShow = false;
	if (!next.reloadRoute) next.reloadShow = false;
	if (!next.fireRoute) next.fireShow = false;
	HudLayerSnapshot prev{};
	AcquireSRWLockExclusive(&g_hudLayerStateLock);
	prev = g_hudLayerPublished;
	const bool changed = !HudLayerSnapshotEqual(prev, next);
	g_hudLayerPublished = next;
	ReleaseSRWLockExclusive(&g_hudLayerStateLock);
	g_hudLayerUiActive.store(next.HasRoutes(), std::memory_order_release);
	if (!changed) return std::nullopt;
	const DWORD now = GetTickCount();
	if (HudLayerOnlyReloadProgressChanged(prev, next)
		&& g_hudLayerLastAnimPostAt && (DWORD)(now - g_hudLayerLastAnimPostAt) < 17u)
		return std::nullopt;
	g_hudLayerLastAnimPostAt = now;
	return HudLayerSyncRequest{static_cast<std::uint32_t>(now), next.ammoShow || next.reloadShow || next.fireShow};
}

HudLayerSnapshot HudLayerReadFrame() {
	AcquireSRWLockShared(&g_hudLayerStateLock);
	const HudLayerSnapshot frame = g_hudLayerPublished;
	ReleaseSRWLockShared(&g_hudLayerStateLock);
	return frame;
}

void HudLayerClearPublishedFrame() {
	AcquireSRWLockExclusive(&g_hudLayerStateLock);
	g_hudLayerPublished = HudLayerSnapshot{};
	ReleaseSRWLockExclusive(&g_hudLayerStateLock);
	HudLayerMarkUiInactive();
}

bool HudLayerUiActive(std::memory_order order) {
	return g_hudLayerUiActive.load(order);
}

void HudLayerMarkUiInactive() {
	g_hudLayerUiActive.store(false, std::memory_order_release);
}
