#include "menu/pages/skeeto_map_hud_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

int MapProgressHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kMapProgressHudMenuItems));
}

bool MapProgressHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageMapProgressHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const PosScaleHudMenuItem* item = SinglePageMenuItemAt(kMapProgressHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case PosScaleHudMenuAction::Toggle:
		g_optMapHud = !g_optMapHud;
		break;
	case PosScaleHudMenuAction::AdjustScale:
		g_mapHudScale = MenuHudScaleCycle(g_mapHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_mapHudScale = HudClampScale(g_mapHudScale);
		MapHudInvalidateFont();
		break;
	case PosScaleHudMenuAction::ResetPosition:
		MapHudResetPos();
		break;
	default:
		return false;
	}
	ClampMapHud();
	SaveSettings();
	Log("menu: maphud=%d align=%d ox=%d oy=%d font=%d",
		g_optMapHud ? 1 : 0, g_mapHudAlign, g_mapHudOffX, g_mapHudOffY, g_mapHudFont);
	EngClientCmd("play buttons/button14");
	return true;
}

bool MapProgressHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageMapProgressHud) return false;
	if (MenuFontAdjustHeld()) {
		g_mapHudFont = ClampAdd(g_mapHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
		MapHudInvalidateFont();
		ClampMapHud();
		SaveSettings();
	} else {
		g_mapHudScale = ClampAdd(g_mapHudScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_mapHudScale = HudClampScale(g_mapHudScale);
		SaveSettings();
	}
	return true;
}