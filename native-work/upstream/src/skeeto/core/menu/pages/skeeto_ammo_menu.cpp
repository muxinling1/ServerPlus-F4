#include "menu/pages/skeeto_ammo_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

void ClampUpgradeAmmoHud() {
	if (g_upgradeAmmoHudAlign < 0) g_upgradeAmmoHudAlign = 0;
	if (g_upgradeAmmoHudAlign > 5) g_upgradeAmmoHudAlign = 5;
	ClampHudAbsCoord(g_upgradeAmmoHudAbs, &g_upgradeAmmoHudOffX, &g_upgradeAmmoHudOffY, -400, 600);
	g_upgradeAmmoHudScale = HudClampScale(g_upgradeAmmoHudScale);
}

int AmmoGfxHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kAmmoGfxHudMenuItems));
}

int UpgradeAmmoHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kUpgradeAmmoHudMenuItems));
}

static bool AmmoGfxHudMenuKeyImpl(int digit, int dir) {
	if (g_menuPage != kMenuPageAmmoGfxHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const AmmoGfxHudMenuItem* item = SinglePageMenuItemAt(kAmmoGfxHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case AmmoGfxHudMenuAction::CycleStyle:
		if (!dir) return MenuSelectChoice(digit);
		g_ammoGfxStyle = MenuCycleValue({0, 1, 3}, g_ammoGfxStyle, dir);
		break;
	case AmmoGfxHudMenuAction::AdjustScale:
		if (!dir) return MenuSelectChoice(digit);
		g_ammoGfxScale = ClampAdd(g_ammoGfxScale, dir * 10, 50, 200);
		break;
	case AmmoGfxHudMenuAction::PosOrReset:
		if (g_ammoGfxStyle == 1) {
			AmmoSegHudResetPos();
		} else if (g_ammoGfxStyle == 3) {
			if (!dir) return MenuSelectChoice(digit);
			g_ammoGfxPos = MenuCycleWrap(g_ammoGfxPos, 0, 3, dir);
		} else return false;
		break;
	default:
		return false;
		break;
	}
	ClampAmmoGfxHud();
	SaveSettings();
	Log("menu: ammoGfx style=%d pos=%d scale=%d ox=%d oy=%d",
		g_ammoGfxStyle, g_ammoGfxPos, g_ammoGfxScale, g_ammoSegOffX, g_ammoSegOffY);
	EngClientCmd("play buttons/button14");
	return true;
}

static bool UpgradeAmmoHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageUpgradeAmmoHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const UpgradeAmmoHudMenuItem* item = SinglePageMenuItemAt(kUpgradeAmmoHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case UpgradeAmmoHudMenuAction::Toggle:
		g_optUpgradeAmmoHud = !g_optUpgradeAmmoHud;
		break;
	case UpgradeAmmoHudMenuAction::AdjustScale:
		g_upgradeAmmoHudScale = MenuHudScaleCycle(g_upgradeAmmoHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_upgradeAmmoHudScale = HudClampScale(g_upgradeAmmoHudScale);
		break;
	case UpgradeAmmoHudMenuAction::ResetPosition:
		UpgradeAmmoHudResetPos();
		break;
	default:
		return false;
		break;
	}
	ClampUpgradeAmmoHud();
	SaveSettings();
	Log("menu: upgradeAmmoHud=%d ox=%d oy=%d scale=%d",
		g_optUpgradeAmmoHud ? 1 : 0, g_upgradeAmmoHudOffX, g_upgradeAmmoHudOffY,
		g_upgradeAmmoHudScale);
	EngClientCmd("play buttons/button14");
	return true;
}


// WAVE4_CPP
int ExtraAmmoHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kExtraAmmoHudMenuItems));
}

static bool ExtraAmmoHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageExtraAmmoHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const ExtraAmmoHudMenuItem* item = SinglePageMenuItemAt(kExtraAmmoHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case ExtraAmmoHudMenuAction::Toggle:
			g_optAmmoHud = !g_optAmmoHud;
			break;
		case ExtraAmmoHudMenuAction::ToggleClipOnly:
			g_optAmmoHudClipOnly = !g_optAmmoHudClipOnly;
			break;
		case ExtraAmmoHudMenuAction::ToggleSecClip:
			g_optAmmoHudSecClip = !g_optAmmoHudSecClip;
			break;
		case ExtraAmmoHudMenuAction::AdjustScale:
			g_ammoHudScale = MenuCycleStep(g_ammoHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			g_ammoHudScale = HudClampScale(g_ammoHudScale);
			break;
		case ExtraAmmoHudMenuAction::ResetPosition:
			AmmoHudResetPos();
			break;
		default:
			return true;
		}
		ClampAmmoHud();
		SaveSettings();
		Log("menu: ammohud=%d clip_only=%d sec_clip=%d ox=%d oy=%d font=%d",
			g_optAmmoHud ? 1 : 0, g_optAmmoHudClipOnly ? 1 : 0, g_optAmmoHudSecClip ? 1 : 0,
			g_ammoHudOffX, g_ammoHudOffY, g_ammoHudFont);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

bool AmmoHudMenuKey(int digit) {
	if (ExtraAmmoHudMenuKeyImpl(digit)) return true;
	if (AmmoGfxHudMenuKeyImpl(digit, 0)) return true;
	return UpgradeAmmoHudMenuKeyImpl(digit);
}

static void MenuBumpHudScaleLocal(int* scale, int delta) {
	if (!scale) return;
	*scale = ClampAdd(*scale, delta, kHudScaleMin, kHudScaleMax);
	*scale = HudClampScale(*scale);
	SaveSettings();
}

static bool ExtraAmmoHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageExtraAmmoHud) return false;

		if (MenuFontAdjustHeld()) {
			g_ammoHudFont = ClampAdd(g_ammoHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			g_ammoHudLayoutFont = g_ammoHudFont;
			ClampAmmoHud();
			SaveSettings();
		} else {
			MenuBumpHudScaleLocal(&g_ammoHudScale, dir * kHudScaleStep);
		}
		return true;
}

bool AmmoHudMenuAdjust(int dir) {
	if (ExtraAmmoHudMenuAdjustImpl(dir)) return true;
	if (g_menuPage == kMenuPageAmmoGfxHud) {
		if (MenuChoiceDigit()) AmmoGfxHudMenuKeyImpl(MenuChoiceDigit(), dir);
		return true;
	}
	if (g_menuPage == kMenuPageUpgradeAmmoHud) {
		g_upgradeAmmoHudScale = ClampAdd(g_upgradeAmmoHudScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_upgradeAmmoHudScale = HudClampScale(g_upgradeAmmoHudScale);
		SaveSettings();
		return true;
	}
	return false;
}

