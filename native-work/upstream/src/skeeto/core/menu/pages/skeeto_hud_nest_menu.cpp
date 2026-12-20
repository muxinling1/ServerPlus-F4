#include "menu/pages/skeeto_hud_nest_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

int ItemHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kItemHudMenuItems));
}

bool ItemHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageItemHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const PosScaleHudMenuItem* item = SinglePageMenuItemAt(kItemHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case PosScaleHudMenuAction::Toggle:
		g_optItemHud = !g_optItemHud;
		if (!g_optItemHud) {
			g_itemHudNade = g_itemHudKit = g_itemHudPills = TW_None;
			g_itemHudSampleAt = 0;
		}
		break;
	case PosScaleHudMenuAction::AdjustScale:
		g_itemHudScale = MenuHudScaleCycle(g_itemHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_itemHudScale = HudClampScale(g_itemHudScale);
		break;
	case PosScaleHudMenuAction::ResetPosition:
		ItemHudResetPos();
		break;
	default:
		return false;
	}
	SaveSettings();
	Log("menu: itemhud=%d scale=%d ox=%d oy=%d", g_optItemHud ? 1 : 0,
		g_itemHudScale, g_itemHudOffX, g_itemHudOffY);
	EngClientCmd("play buttons/button14");
	return true;
}

bool ItemHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageItemHud) return false;
	g_itemHudScale = ClampAdd(g_itemHudScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
	g_itemHudScale = HudClampScale(g_itemHudScale);
	SaveSettings();
	return true;
}