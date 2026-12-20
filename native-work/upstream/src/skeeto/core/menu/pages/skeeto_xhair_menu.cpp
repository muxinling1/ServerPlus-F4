#include "menu/pages/skeeto_xhair_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "shared/skeeto_tex_xhair_externs.h"
#include "view/skeeto_xhair_engine.h"

extern void XhairNotifyChanged();
extern void XhairTick();
extern bool g_optGunDebugSpread;
extern char g_texXhairRecoveryBlockedMat[80];
extern int g_texXhairRecoveryCount;
extern DWORD g_texXhairCreateRetryAt;
extern int g_texXhairCreateFailures;

extern bool g_reachAnimSuppress;
extern DWORD g_reachAnimHoldUntil;
extern int g_reachLogLeft;
extern char g_texXhairBound[80];
static constexpr int kSfxVolStep = 10;

void XhairToggleHideOnReachFromMenu() {
	g_xhairSettings.hideOnReach = !g_xhairSettings.hideOnReach;
	if (!g_xhairSettings.hideOnReach) {
		g_reachAnimSuppress = false;
		g_reachAnimHoldUntil = 0;
	} else {
		g_reachLogLeft = 64;
	}
	SaveSettings();
	Log("menu: xhairHideOnReach=%d", g_xhairSettings.hideOnReach ? 1 : 0);
}

static int CycleWrapDir(int v, int lo, int hi, int dir) {
	if (hi < lo) return lo;
	if (v < lo || v > hi) v = lo;
	if (dir < 0) return v <= lo ? hi : v - 1;
	return v >= hi ? lo : v + 1;
}

static void MenuAdjustStaticCrosshair(int dir) {
	if (!g_menuVisible || g_menuPage != kMenuPageStaticCrosshair) return;
	const auto* item = StaticCrosshairMenuItemAt(g_menuSub, MenuChoiceDigit());
	if (!item) return;
	const int step = dir < 0 ? -1 : 1;
	XhairTune& tune = XhairT();
	switch (item->action) {
	case StaticCrosshairMenuAction::CycleStyle: {
		const int next = CycleWrapDir(g_xhairSettings.style, 0, kXhairStyleCount - 1, step);
		if (next == g_xhairSettings.style) return;
		g_xhairSettings.style = next;
		break;
	}
	case StaticCrosshairMenuAction::CycleColor: {
		const int next = CycleWrapDir(tune.color, 0, kXhairColorCount - 1, step);
		if (next == tune.color) return;
		tune.color = next;
		break;
	}
	case StaticCrosshairMenuAction::CycleSize: {
		const int next = ClampAdd(tune.size, step * 10, 50, 200);
		if (next == tune.size) return;
		tune.size = next;
		break;
	}
	case StaticCrosshairMenuAction::CycleLength: {
		const int next = ClampAdd(tune.length, step, 2, 24);
		if (next == tune.length) return;
		tune.length = next;
		break;
	}
	case StaticCrosshairMenuAction::CycleGap: {
		const int next = ClampAdd(tune.gap, step, 0, 16);
		if (next == tune.gap) return;
		tune.gap = next;
		break;
	}
	case StaticCrosshairMenuAction::CycleThick: {
		const int next = ClampAdd(tune.thick, step, 1, 8);
		if (next == tune.thick) return;
		tune.thick = next;
		break;
	}
	case StaticCrosshairMenuAction::CycleDot: {
		const int next = ClampAdd(tune.dot, step, 0, 12);
		if (next == tune.dot) return;
		tune.dot = next;
		break;
	}
	case StaticCrosshairMenuAction::CycleOutline: {
		const int next = ClampAdd(tune.outline, step, 0, 4);
		if (next == tune.outline) return;
		tune.outline = next;
		break;
	}
	case StaticCrosshairMenuAction::AdjustAlpha: {
		const int next = ClampAdd(tune.alpha, step * kSfxVolStep, 10, 100);
		if (next == tune.alpha) return;
		tune.alpha = next;
		break;
	}
	default:
		return;
	}
	ClampXhair();
	SaveSettings();
	XhairNotifyChanged();
	XhairTick();
	EngClientCmd("play buttons/button14");
}

static void MenuAdjustRingCrosshair(int dir) {
	if (!g_menuVisible || g_menuPage != kMenuPageRingCrosshair) return;
	const auto* item = SinglePageMenuItemAt(kRingCrosshairMenuItems, g_menuSub, MenuChoiceDigit());
	if (!item) return;
	const int step = dir < 0 ? -1 : 1;
	switch (item->action) {
	case RingCrosshairMenuAction::CycleColor:
		g_xhairSettings.ringColor = CycleWrapDir(g_xhairSettings.ringColor, 0, kXhairColorCount - 1, step);
		break;
	case RingCrosshairMenuAction::CycleMode:
		g_xhairSettings.ringMode = (g_xhairSettings.ringMode == 0) ? 2 : 0;
		break;
	case RingCrosshairMenuAction::CycleAlpha: {
		const int next = ClampAdd(g_xhairSettings.ringAlpha, step * 10, 10, 100);
		if (next == g_xhairSettings.ringAlpha) return;
		g_xhairSettings.ringAlpha = next;
		break;
	}
	default:
		return;
	}
	XhairEngineInvalidate();
	ClampXhair();
	SaveSettings();
	XhairTick();
	EngClientCmd("play buttons/button14");
}

static void MenuAdjustTextureCrosshair(int dir) {
	if (!g_menuVisible || g_menuPage != kMenuPageTextureCrosshair) return;
	const auto* item = SinglePageMenuItemAt(kTextureCrosshairMenuItems, g_menuSub, MenuChoiceDigit());
	if (!item) return;
	const int step = dir < 0 ? -1 : 1;
	switch (item->action) {
	case TextureCrosshairMenuAction::CycleMaterial: {
		TexXhairRememberCurrent();
		TexXhairRefreshList();
		if (g_texXhairCount <= 0) {
			Log("menu: xhairTex no materials (drop vmt into materials/skeeto/xhair/)");
			EngClientCmd("play buttons/button10");
			return;
		}
		int idx = TexXhairIndexOf(g_xhairSettings.textureMaterial);
		if (idx < 0) idx = 0;
		else idx = (idx + (step < 0 ? g_texXhairCount - 1 : 1)) % g_texXhairCount;
		strncpy(g_xhairSettings.textureMaterial, g_texXhairList[idx], sizeof(g_xhairSettings.textureMaterial) - 1);
		g_xhairSettings.textureMaterial[sizeof(g_xhairSettings.textureMaterial) - 1] = 0;
		g_texXhairBound[0] = 0;
		g_texXhairRecoveryBlockedMat[0] = 0;
		g_texXhairRecoveryCount = 0;
		g_texXhairCreateRetryAt = 0;
		g_texXhairCreateFailures = 0;
		TexXhairApplyCurrentOrDefault();
		ClampXhair();
		SaveSettings();
		Log("menu: xhairTexMat=%s (%d/%d) size=%d full=%d", g_xhairSettings.textureMaterial, idx + 1, g_texXhairCount,
			g_xhairSettings.textureSize, g_xhairSettings.textureFullscreen ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return;
	}
	case TextureCrosshairMenuAction::CycleSize: {
		if (g_xhairSettings.textureFullscreen) return;
		const int next = ClampAdd(g_xhairSettings.textureSize, step * kTexXhairSizeStep, kTexXhairSizeMin, kTexXhairSizeMax);
		if (next == g_xhairSettings.textureSize) return;
		g_xhairSettings.textureSize = next;
		ClampXhair();
		SaveSettings();
		Log("menu: xhairTexSize=%d", g_xhairSettings.textureSize);
		EngClientCmd("play buttons/button14");
		return;
	}
	default:
		return;
	}
}

static void MenuAdjustThirdPersonCrosshair(int dir) {
	if (!g_menuVisible || g_menuPage != kMenuPageXhairThirdPerson) return;
	const auto* item = XhairTpMenuItemAt(MenuChoiceDigit());
	if (!item) return;
	const int step = dir < 0 ? -1 : 1;
	switch (item->action) {
	case XhairTpMenuAction::CycleStyle: {
		const int next = CycleWrapDir(g_xhairSettings.thirdPersonStyle, 0, kXhairTpStyleCount - 1, step);
		if (next == g_xhairSettings.thirdPersonStyle) return;
		g_xhairSettings.thirdPersonStyle = next;
		break;
	}
	case XhairTpMenuAction::CycleColor: {
		const int next = CycleWrapDir(g_xhairSettings.thirdPersonColor, 0, kXhairColorCount - 1, step);
		if (next == g_xhairSettings.thirdPersonColor) return;
		g_xhairSettings.thirdPersonColor = next;
		break;
	}
	case XhairTpMenuAction::CycleSize: {
		const int next = ClampAdd(g_xhairSettings.thirdPersonSize, step * 10, 60, 320);
		if (next == g_xhairSettings.thirdPersonSize) return;
		g_xhairSettings.thirdPersonSize = next;
		break;
	}
	default:
		return;
	}
	ClampXhair();
	SaveSettings();
	EngClientCmd("play buttons/button14");
}


bool XhairMenuAdjust(int dir) {
	if (g_menuPage == kMenuPageStaticCrosshair) { MenuAdjustStaticCrosshair(dir); return true; }
	if (g_menuPage == kMenuPageRingCrosshair) { MenuAdjustRingCrosshair(dir); return true; }
	if (g_menuPage == kMenuPageTextureCrosshair) { MenuAdjustTextureCrosshair(dir); return true; }
	if (g_menuPage == kMenuPageXhairThirdPerson) { MenuAdjustThirdPersonCrosshair(dir); return true; }
	return false;
}

bool XhairMenuKey(int digit) {
	if (g_menuPage == kMenuPageCrosshairHub) {
	if (digit == 0) {
		g_menuPage = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const CrosshairHubMenuItem* item = SinglePageMenuItemAt(kCrosshairHubMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case CrosshairHubMenuAction::ToggleHideAll:
		g_xhairSettings.hideAll = !g_xhairSettings.hideAll;
		SaveSettings();
		XhairNotifyChanged();
		XhairTick();
		Log("menu: hideAllXhair=%d", g_xhairSettings.hideAll ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return true;
	case CrosshairHubMenuAction::OpenStatic:
		g_menuPage = kMenuPageStaticCrosshair;
		EngClientCmd("play buttons/button14");
		return true;
	case CrosshairHubMenuAction::OpenRing:
		g_menuPage = kMenuPageRingCrosshair;
		EngClientCmd("play buttons/button14");
		return true;
	case CrosshairHubMenuAction::OpenTexture:
		g_menuPage = kMenuPageTextureCrosshair;
		EngClientCmd("play buttons/button14");
		return true;
	case CrosshairHubMenuAction::OpenThirdPerson:
		g_menuPage = kMenuPageXhairThirdPerson;
		EngClientCmd("play buttons/button14");
		return true;
	case CrosshairHubMenuAction::ToggleHideOnReach:
		XhairToggleHideOnReachFromMenu();
		EngClientCmd("play buttons/button14");
		return true;
	default:
		return true;
	}
		return true;
	}
	if (g_menuPage == kMenuPageStaticCrosshair) {
	if (digit == 0) {
		g_menuPage = kMenuPageCrosshairHub;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const StaticCrosshairMenuItem* item = StaticCrosshairMenuItemAt(g_menuSub, digit);
	if (!item) return false;
	if (StaticCrosshairAdjustable(item->action)) {
		return MenuSelectChoice(digit);
	}
	switch (item->action) {
	case StaticCrosshairMenuAction::Toggle:
		g_xhairSettings.enabled = !g_xhairSettings.enabled;
		XhairEngineInvalidate();
		Log("menu: xhair=%d", g_xhairSettings.enabled ? 1 : 0);
		break;
	case StaticCrosshairMenuAction::ResetStyle:
		XhairResetCurrentStyle();
		Log("menu: xhair reset style=%d", g_xhairSettings.style);
		break;
	default:
		return true;
	}
	ClampXhair();
	SaveSettings();
	XhairNotifyChanged();
	XhairTick();
	EngClientCmd("play buttons/button14");
	return true;
		return true;
	}
	if (g_menuPage == kMenuPageRingCrosshair) {
	if (digit == 0) {
		g_menuPage = kMenuPageCrosshairHub;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const RingCrosshairMenuItem* item = SinglePageMenuItemAt(kRingCrosshairMenuItems, g_menuSub, digit);
	if (!item) return false;
	if (item->action == RingCrosshairMenuAction::CycleColor
		|| item->action == RingCrosshairMenuAction::CycleMode
		|| item->action == RingCrosshairMenuAction::CycleAlpha) {
		return MenuSelectChoice(digit);
	}
	switch (item->action) {
	case RingCrosshairMenuAction::Toggle:
		g_xhairSettings.ringEnabled = !g_xhairSettings.ringEnabled;
		XhairEngineInvalidate();
		Log("menu: xhairRing=%d", g_xhairSettings.ringEnabled ? 1 : 0);
		break;
	case RingCrosshairMenuAction::ToggleGunDebugSpread:
		g_optGunDebugSpread = !g_optGunDebugSpread;
		ClientUxApplyForceCvars(true);
		Log("menu: gunDebugSpread=%d local=%d",
			g_optGunDebugSpread ? 1 : 0, EngLocal());
		break;
	case RingCrosshairMenuAction::OpenCf:
		g_menuPage = kMenuPageCfCrosshair;
		g_menuSub = 0;
		MenuMarkDirty();
		EngClientCmd("play buttons/button14");
		return true;
	default:
		return true;
	}
	ClampXhair();
	SaveSettings();
	XhairTick();
	EngClientCmd("play buttons/button14");
	return true;
		return true;
	}
	if (g_menuPage == kMenuPageTextureCrosshair) {
	if (digit == 0) {
		g_menuPage = kMenuPageCrosshairHub;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const TextureCrosshairMenuItem* item = SinglePageMenuItemAt(kTextureCrosshairMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case TextureCrosshairMenuAction::Toggle:
		g_xhairSettings.textureEnabled = !g_xhairSettings.textureEnabled;
		if (g_xhairSettings.textureEnabled) {
			g_texXhairRecoveryBlockedMat[0] = 0;
			g_texXhairRecoveryCount = 0;
			g_texXhairCreateRetryAt = 0;
			g_texXhairCreateFailures = 0;
			TexXhairRefreshList();
			TexXhairPickCurrent();
		}
		SaveSettings();
		Log("menu: xhairTex=%d mat=%s size=%d", g_xhairSettings.textureEnabled ? 1 : 0,
			g_xhairSettings.textureMaterial[0] ? g_xhairSettings.textureMaterial : "-", g_xhairSettings.textureSize);
		EngClientCmd("play buttons/button14");
		return true;
	case TextureCrosshairMenuAction::CycleMaterial:
		return MenuSelectChoice(digit);
	case TextureCrosshairMenuAction::ToggleFullScreen:
		g_xhairSettings.textureFullscreen = !g_xhairSettings.textureFullscreen;
		SaveSettings();
		Log("menu: xhairTexFull=%d", g_xhairSettings.textureFullscreen ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return true;
	case TextureCrosshairMenuAction::CycleSize:
		return g_xhairSettings.textureFullscreen ? true : MenuSelectChoice(digit);
	default:
		return true;
	}
		return true;
	}
	if (g_menuPage == kMenuPageXhairThirdPerson) {
	if (digit == 0) {
		g_menuPage = kMenuPageCrosshairHub;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const XhairTpMenuItem* item = XhairTpMenuItemAt(digit);
	if (!item) return false;
	switch (item->action) {
	case XhairTpMenuAction::Toggle:
		g_xhairSettings.thirdPersonEnabled = !g_xhairSettings.thirdPersonEnabled;
		XhairEngineInvalidate();
		Log("menu: xhairThirdPersonFix=%d", g_xhairSettings.thirdPersonEnabled ? 1 : 0);
		break;
	case XhairTpMenuAction::CycleStyle:
	case XhairTpMenuAction::CycleColor:
	case XhairTpMenuAction::CycleSize:
		return MenuSelectChoice(digit);
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
		return true;
	}
	return false;
}

