#include "menu/pages/skeeto_laser_round_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

int LaserRoundNoticeMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kLaserRoundNoticeMenuItems));
}

static bool LaserRoundNoticeMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageLaserRoundNotice) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const LaserRoundNoticeMenuItem* item = SinglePageMenuItemAt(kLaserRoundNoticeMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case LaserRoundNoticeMenuAction::Toggle:
		LaserRoundSetEnabled(!LaserRoundNoticeEnabled());
		break;
	case LaserRoundNoticeMenuAction::AdjustScale:
		LaserRoundSetHudScale(MenuCycleStep(LaserRoundMenuState().scale, kHudScaleMin, kHudScaleMax, kHudScaleStep));
		break;
	case LaserRoundNoticeMenuAction::ResetPosition:
		LaserRoundHudResetPos();
		break;
	default:
		return false;
	}
	ClampLaserRoundHud();
	SaveSettings();
	const auto hud = LaserRoundMenuState();
	Log("menu: laserRoundNotice=%d ox=%d oy=%d font=%d scale=%d",
		LaserRoundNoticeEnabled() ? 1 : 0, hud.offX, hud.offY, hud.font, hud.scale);
	EngClientCmd("play buttons/button14");
	return true;
}

static bool LaserRoundNoticeMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageLaserRoundNotice) return false;
	if (MenuFontAdjustHeld()) {
		LaserRoundSetHudFont(ClampAdd(LaserRoundMenuState().font, dir * kHudFontStep, kHudFontMin, kHudFontMax));
		ClampLaserRoundHud();
		SaveSettings();
	} else {
		const int scale = ClampAdd(LaserRoundMenuState().scale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		LaserRoundSetHudScale(HudClampScale(scale));
		SaveSettings();
	}
	return true;
}

bool LaserRoundNoticeMenuKey(int digit) {
	return LaserRoundNoticeMenuKeyImpl(digit);
}

bool LaserRoundNoticeMenuAdjust(int dir) {
	return LaserRoundNoticeMenuAdjustImpl(dir);
}