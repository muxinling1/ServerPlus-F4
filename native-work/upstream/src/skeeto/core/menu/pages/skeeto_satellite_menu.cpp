#include "menu/pages/skeeto_satellite_menu.h"
#include "clientux/system/skeeto_throw_land.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "view/skeeto_xhair_palette.h"

static int CycleWrapLocal(int v, int lo, int hi) {
	if (hi <= lo) return lo;
	++v;
	if (v >= hi) v = lo;
	return v;
}

int ControlHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kControlHudMenuItems));
}

int RescueProgressHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kRescueProgressHudMenuItems));
}

int InteractHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kInteractHudMenuItems));
}

bool ControlHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageControlHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const ControlHudMenuItem* item = SinglePageMenuItemAt(kControlHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case ControlHudMenuAction::Toggle:
		g_capHudSettings.enabled = !g_capHudSettings.enabled;
		break;
	case ControlHudMenuAction::AdjustScale:
		g_capHudSettings.scale = MenuHudScaleCycle(g_capHudSettings.scale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_capHudSettings.scale = HudClampScale(g_capHudSettings.scale);
		break;
	case ControlHudMenuAction::ResetPosition:
		CapHudResetPos();
		break;
	case ControlHudMenuAction::CycleCapHunter:
		g_capHudSettings.colors[0] = CycleWrapLocal(g_capHudSettings.colors[0], 0, kXhairColorCount);
		break;
	case ControlHudMenuAction::CycleCapJockey:
		g_capHudSettings.colors[1] = CycleWrapLocal(g_capHudSettings.colors[1], 0, kXhairColorCount);
		break;
	case ControlHudMenuAction::CycleCapSmoker:
		g_capHudSettings.colors[2] = CycleWrapLocal(g_capHudSettings.colors[2], 0, kXhairColorCount);
		break;
	case ControlHudMenuAction::CycleCapCharger:
		g_capHudSettings.colors[3] = CycleWrapLocal(g_capHudSettings.colors[3], 0, kXhairColorCount);
		break;
	default:
		return false;
		break;
	}
	ClampCapHud();
	SaveSettings();
	Log("menu: caphud=%d ox=%d oy=%d font=%d",
		g_capHudSettings.enabled ? 1 : 0, g_capHudSettings.offsetX, g_capHudSettings.offsetY, g_capHudSettings.font);
	EngClientCmd("play buttons/button14");
	return true;
}

bool RescueProgressHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageRescueProgressHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const PosScaleHudMenuItem* item = SinglePageMenuItemAt(kRescueProgressHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case PosScaleHudMenuAction::Toggle:
		g_optReviveHud = !g_optReviveHud;
		break;
	case PosScaleHudMenuAction::AdjustScale:
		g_revHudScale = MenuHudScaleCycle(g_revHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_revHudScale = HudClampScale(g_revHudScale);
		break;
	case PosScaleHudMenuAction::ResetPosition:
		ReviveHudResetPos();
		break;
	default:
		return false;
		break;
	}
	ClampReviveHud();
	SaveSettings();
	Log("menu: revivehud=%d ox=%d oy=%d font=%d",
		g_optReviveHud ? 1 : 0, g_revHudOffX, g_revHudOffY, g_revHudFont);
	EngClientCmd("play buttons/button14");
	return true;
}

bool InteractHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageInteractHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const InteractHudMenuItem* item = SinglePageMenuItemAt(kInteractHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case InteractHudMenuAction::Toggle:
		g_optInteractHud = !g_optInteractHud;
		break;
	case InteractHudMenuAction::AdjustScale:
		g_interactHudScale = MenuHudScaleCycle(g_interactHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_interactHudScale = HudClampScale(g_interactHudScale);
		break;
	case InteractHudMenuAction::CycleStyle:
		g_selfInteractionStyle = interaction_hud::NextStyle(g_selfInteractionStyle);
		break;
	case InteractHudMenuAction::ResetPosition:
		InteractHudResetPos();
		break;
	default:
		return false;
		break;
	}
	ClampInteractHud();
	SaveSettings();
	Log("menu: interacthud=%d ox=%d oy=%d font=%d scale=%d",
		g_optInteractHud ? 1 : 0, g_interactHudOffX, g_interactHudOffY,
		g_interactHudFont, g_interactHudScale);
	EngClientCmd("play buttons/button14");
	return true;
}


// WAVE4_CPP
int AdrenalineHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kAdrenalineHudMenuItems));
}

int ShoveHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kShoveHudMenuItems));
}

int HazardHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kHazardHudMenuItems));
}

static bool AdrenalineHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageAdrenalineHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const AdrenalineHudMenuItem* item = SinglePageMenuItemAt(kAdrenalineHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case AdrenalineHudMenuAction::Toggle:
			g_optAdrenHud = !g_optAdrenHud;
			break;
		case AdrenalineHudMenuAction::AdjustScale:
			g_adrenHudScale = MenuCycleStep(g_adrenHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			g_adrenHudScale = HudClampScale(g_adrenHudScale);
			break;
		case AdrenalineHudMenuAction::ResetPosition:
			AdrenHudResetPos();
			Log("menu: adrenhud pos reset");
			break;
		default:
			return true;
		}
		ClampAdrenHud();
		SaveSettings();
		Log("menu: adrenhud=%d ox=%d oy=%d font=%d",
			g_optAdrenHud ? 1 : 0, g_adrenHudOffX, g_adrenHudOffY, g_adrenHudFont);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool ShoveHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageShoveHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const ShoveHudMenuItem* item = SinglePageMenuItemAt(kShoveHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case ShoveHudMenuAction::Toggle:
			g_optShoveHud = !g_optShoveHud;
			break;
		case ShoveHudMenuAction::AdjustScale:
			g_shoveHudScale = MenuCycleStep(g_shoveHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			g_shoveHudScale = HudClampScale(g_shoveHudScale);
			break;
		case ShoveHudMenuAction::ToggleTexture:
			g_shoveHudTexture = !g_shoveHudTexture;
			break;
		case ShoveHudMenuAction::ResetPosition:
			ShoveHudResetPos();
			Log("menu: shovehud pos reset");
			break;
		default:
			return true;
		}
		ClampShoveHud();
		SaveSettings();
		Log("menu: shovehud=%d ox=%d oy=%d font=%d",
			g_optShoveHud ? 1 : 0, g_shoveHudOffX, g_shoveHudOffY, g_shoveHudFont);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool HazardHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageHazardHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const HazardHudMenuItem* item = SinglePageMenuItemAt(kHazardHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case HazardHudMenuAction::ToggleMolotov:
			g_optHazMolotov = !g_optHazMolotov;
			if (!g_optHazMolotov) HazHudClearKind(kHazMolotov);
			break;
		case HazardHudMenuAction::ToggleBile:
			g_optHazBileJar = !g_optHazBileJar;
			if (!g_optHazBileJar) HazHudClearKind(kHazBileGround);
			break;
		case HazardHudMenuAction::ToggleSpitter:
			g_optHazSpitter = !g_optHazSpitter;
			if (!g_optHazSpitter) HazHudClearKind(kHazSpitGround);
			break;
		case HazardHudMenuAction::AdjustScale:
			g_hazHudScale = MenuCycleStep(g_hazHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			g_hazHudScale = HudClampScale(g_hazHudScale);
			break;
		case HazardHudMenuAction::ResetPosition:
			HazHudResetPos();
			break;
		default:
			return true;
		}
		ClampHazHud();
		SaveSettings();
		Log("menu: haz mol=%d bile=%d spit=%d ox=%d oy=%d font=%d",
			g_optHazMolotov ? 1 : 0, g_optHazBileJar ? 1 : 0, g_optHazSpitter ? 1 : 0,
			g_hazHudOffX, g_hazHudOffY, g_hazHudFont);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

bool AdrenalineHudMenuKey(int digit) { return AdrenalineHudMenuKeyImpl(digit); }

bool ShoveHudMenuKey(int digit) { return ShoveHudMenuKeyImpl(digit); }

bool HazardHudMenuKey(int digit) { return HazardHudMenuKeyImpl(digit); }

static void MenuBumpHudScaleLocal(int* scale, int delta) {
	if (!scale) return;
	*scale = ClampAdd(*scale, delta, kHudScaleMin, kHudScaleMax);
	*scale = HudClampScale(*scale);
	SaveSettings();
}

static bool AdrenalineHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageAdrenalineHud) return false;

		if (MenuFontAdjustHeld()) {
			g_adrenHudFont = ClampAdd(g_adrenHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			AdrenHudInvalidateFont();
			ClampAdrenHud();
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_adrenHudScale, dir * kHudScaleStep);
		return true;
}

static bool ShoveHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageShoveHud) return false;

		if (MenuFontAdjustHeld()) {
			g_shoveHudFont = ClampAdd(g_shoveHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			ShoveHudInvalidateFont();
			ClampShoveHud();
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_shoveHudScale, dir * kHudScaleStep);
		return true;
}

static bool HazardHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageHazardHud) return false;

		if (MenuFontAdjustHeld()) {
			g_hazHudFont = ClampAdd(g_hazHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			HazHudInvalidateFont();
			ClampHazHud();
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_hazHudScale, dir * kHudScaleStep);
		return true;
}




// WAVE5_CPP
int FireGateHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kFireGateHudMenuItems));
}

static bool FireGateHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageFireGateHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const FireGateHudMenuItem* item = SinglePageMenuItemAt(kFireGateHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case FireGateHudMenuAction::Toggle:
		g_optFireGateHud = !g_optFireGateHud;
		break;
	case FireGateHudMenuAction::CycleSize:
		g_fireGateHudSize = MenuCycleStep(g_fireGateHudSize, 36, 180, 4);
		break;
	case FireGateHudMenuAction::ResetPosition:
		FireGateHudResetPos();
		break;
	case FireGateHudMenuAction::CycleSide:
		g_fireGateHudSide = (g_fireGateHudSide + 1) % 4;
		break;
	case FireGateHudMenuAction::ToggleReload:
		g_fireGateHudReload = !g_fireGateHudReload;
		break;
	case FireGateHudMenuAction::ToggleFire:
		g_fireGateHudFire = !g_fireGateHudFire;
		break;
	default:
		return false;
	}
	ClampFireGateHud();
	SaveSettings();
	Log("menu: firegatehud=%d ox=%d oy=%d size=%d side=%d",
		g_optFireGateHud ? 1 : 0, g_fireGateHudOffX, g_fireGateHudOffY, g_fireGateHudSize,
		g_fireGateHudSide);
	EngClientCmd("play buttons/button14");
	return true;
}

static bool FireGateHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageFireGateHud) return false;
	g_fireGateHudSize = ClampAdd(g_fireGateHudSize, dir * 4, 36, 180);
	ClampFireGateHud();
	SaveSettings();
	return true;
}

bool FireGateHudMenuKey(int digit) { return FireGateHudMenuKeyImpl(digit); }

bool SatelliteHudMenuAdjust(int dir) {
	if (AdrenalineHudMenuAdjustImpl(dir)) return true;
	if (ShoveHudMenuAdjustImpl(dir)) return true;
	if (HazardHudMenuAdjustImpl(dir)) return true;
	if (FireGateHudMenuAdjustImpl(dir)) return true;
	if (g_menuPage == kMenuPageControlHud) {
		if (MenuFontAdjustHeld()) {
			g_capHudSettings.font = ClampAdd(g_capHudSettings.font, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			CapHudInvalidateFont();
			ClampCapHud();
			SaveSettings();
		} else {
			g_capHudSettings.scale = ClampAdd(g_capHudSettings.scale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
			g_capHudSettings.scale = HudClampScale(g_capHudSettings.scale);
			SaveSettings();
		}
		return true;
	}
	if (g_menuPage == kMenuPageRescueProgressHud) {
		if (MenuFontAdjustHeld()) {
			g_revHudFont = ClampAdd(g_revHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			ReviveHudInvalidateFont();
			ClampReviveHud();
			SaveSettings();
		} else {
			g_revHudScale = ClampAdd(g_revHudScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
			g_revHudScale = HudClampScale(g_revHudScale);
			SaveSettings();
		}
		return true;
	}
	if (g_menuPage == kMenuPageInteractHud) {
		g_interactHudScale = ClampAdd(g_interactHudScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_interactHudScale = HudClampScale(g_interactHudScale);
		SaveSettings();
		return true;
	}
	return false;
}
