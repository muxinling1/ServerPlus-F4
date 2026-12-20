#include "menu/pages/skeeto_mate_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

int MateAlertMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kMateAlertMenuItems));
}

bool MateAlertHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageMateLast && g_menuPage != kMenuPageMateLow && g_menuPage != kMenuPageMateSave)
		return false;
	const int kind = g_menuPage == kMenuPageMateLast ? 0 : (g_menuPage == kMenuPageMateLow ? 1 : 2);
	bool* opt = kind == 0 ? &g_optMateLastLife : (kind == 1 ? &g_optMateLowHp : &g_optMateSave);
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const MateAlertMenuItem* item = SinglePageMenuItemAt(kMateAlertMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case MateAlertMenuAction::Toggle:
		*opt = !*opt;
		if (!*opt) MateAlertDropKind(kind);
		if (kind == 2 && !*opt && !g_optWorldRescue) WorldNoticeClearPinTrack();
		break;
	case MateAlertMenuAction::ToggleTexture:
		g_mateAlertTexture[kind] = !g_mateAlertTexture[kind];
		break;
	case MateAlertMenuAction::AdjustScale:
		g_matePlace[kind].scale = MenuHudScaleCycle(g_matePlace[kind].scale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_matePlace[kind].scale = HudClampScale(g_matePlace[kind].scale);
		break;
	case MateAlertMenuAction::ResetPosition:
		MateAlertResetKind(kind);
		break;
	default:
		return false;
	}
	ClampMateAlert();
	SaveSettings();
	Log("menu: mate kind=%d on=%d ox=%d oy=%d scale=%d",
		kind, *opt ? 1 : 0, g_matePlace[kind].ox, g_matePlace[kind].oy, g_matePlace[kind].scale);
	EngClientCmd("play buttons/button14");
	return true;
}

bool MateAlertHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageMateLast && g_menuPage != kMenuPageMateLow && g_menuPage != kMenuPageMateSave)
		return false;
	const int kind = g_menuPage == kMenuPageMateLast ? 0 : (g_menuPage == kMenuPageMateLow ? 1 : 2);
	g_matePlace[kind].scale = ClampAdd(g_matePlace[kind].scale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
	g_matePlace[kind].scale = HudClampScale(g_matePlace[kind].scale);
	SaveSettings();
	return true;
}