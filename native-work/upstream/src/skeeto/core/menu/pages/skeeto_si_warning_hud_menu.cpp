#include "menu/pages/skeeto_si_warning_hud_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"
#include "menu/pages/skeeto_local_listen_menu_externs.h"

static void SiWarningHudResetPos() {
	g_siWarnAbs = false;
	g_siWarnAlign = 4;
	g_siWarnOffX = 0;
	g_siWarnOffY = 72;
}

bool SiWarningHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageSiWarningHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		g_menuSub = 3;
		g_menuPagePrev = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const SiWarningMenuItem* item = SinglePageMenuItemAt(kSiWarningMenuItems, g_menuSub, digit);
	if (!item) return true;
	switch (item->action) {
	case SiWarningMenuAction::ToggleSpawn:
		g_optClientSiSpawnHud = !g_optClientSiSpawnHud;
		break;
	case SiWarningMenuAction::ToggleProximity:
		g_optClientSiProximityHud = !g_optClientSiProximityHud;
		break;
	case SiWarningMenuAction::CycleStyle:
		g_siWarnStyle = g_siWarnStyle ? 0 : 1;
		break;
	case SiWarningMenuAction::AdjustSize:
		g_siWarnScale = CycleStepBridge(g_siWarnScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_siWarnScale = HudClampScale(g_siWarnScale);
		break;
	case SiWarningMenuAction::ResetPosition:
		SiWarningHudResetPos();
		break;
	default:
		return true;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

bool SiWarningHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageSiWarningHud) return false;
	MenuBumpHudScaleBridge(&g_siWarnScale, dir * kHudScaleStep);
	return true;
}