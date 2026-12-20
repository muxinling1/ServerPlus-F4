#include "menu/pages/skeeto_navigation_menu.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "menu/pages/skeeto_interact_scan_menu.h"
#include "hud/world/skeeto_route_progress_hud_externs.h"

int g_navMenuSel = -1;

static void NavMenuSetAndSave(int index, int value) {
	skeeto_nav::Set(index, value);
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	MenuMarkDirty();
}

void NavMenuAdjust(int direction) {
	if (!NavMenuHasSettingSelection()) return;
	const int index = g_navMenuSel;
	if (index <= 0 || index >= skeeto_nav::kSettingCount) return;
	int value = skeeto_nav::Get(index);
	if (skeeto_nav::Maximum(index) == 1)
		value = value ? 0 : 1;
	else if (index == 9)
		value = (value + direction + (int)skeeto_nav::GoalCount() + 1) % ((int)skeeto_nav::GoalCount() + 1);
	else if (index == kNavStyleSetting)
		value = (value + direction + 4) % 4;
	else if (index == kNavArrowColorSetting)
		value = (value + direction + 7) % 7;
	else
		value = ClampAdd(value, direction * NavMenuStep(index), skeeto_nav::Minimum(index), skeeto_nav::Maximum(index));
	NavMenuSetAndSave(index, value);
}

bool NavigationMenuKey(int digit) {
	if (!(g_menuPage == kMenuPageNavigation || g_menuPage == kMenuPageNavDisplay
		|| g_menuPage == kMenuPageNavRoute || g_menuPage == kMenuPageNavSupplies
		|| g_menuPage == kMenuPageNavWeapons)) return false;
	const bool categoryRoot = g_menuPage == kMenuPageNavigation;
	if (digit == 0) {
		g_menuPage = categoryRoot ? 0 : kMenuPageNavigation;
		g_menuSub = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (categoryRoot) {
		if (digit >= 1 && digit <= NavCategoryItemCount()) {
			g_menuPage = kNavCategoryItems[digit - 1].targetPage;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		}
		return false;
	}
	const int row = digit - 1;
	const int index = NavMenuSettingIndexForRow(g_menuPage, g_menuSub, row);
	if (index >= 0) {
		if (index == 0) {
			// The minimap master is a direct action, not an adjustable row.
			g_navMenuSel = -1;
			NavMenuSetAndSave(0, skeeto_nav::Enabled() ? 0 : 1);
		} else {
			g_navMenuSel = index;
			if (skeeto_nav::Maximum(index) == 1 || index == kNavStyleSetting) NavMenuAdjust(+1);
		}
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageNavDisplay && g_menuSub == 1 && digit == 4 && skeeto_nav::Enabled()) {
		g_navMenuSel = -1;
		MenuToggle();
		skeeto_nav::BeginEdit();
		return true;
	}
	if (g_menuPage == kMenuPageNavRoute && digit == 4 && skeeto_nav::Active()) {
		g_navMenuSel = -1;
		skeeto_nav::Reload();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageNavRoute && digit == 7
		&& skeeto_nav::Get(8) && skeeto_nav::Get(44) && skeeto_nav::Get(kNavWorldHudSetting)) {
		g_navMenuSel = -1;
		MenuToggle();
		skeeto_nav::BeginWorldHudEdit();
		return true;
	}
	return false;
}

bool RouteProgressHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageRouteProgressHud) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageSkeetoScript;
		g_menuSub = 1;
		MenuMarkDirty();
		EngClientCmd("play buttons/button11");
		return true;
	}
	const RouteProgressHudMenuItem* item = SinglePageMenuItemAt(kRouteProgressHudMenuItems, g_menuSub, digit);
	if (!item) return true;
	switch (item->action) {
	case RouteProgressHudMenuAction::Toggle:
		g_optRouteProgressHud = !g_optRouteProgressHud;
		skeeto_nav::SetProgressEnabled(g_optRouteProgressHud && SkeetoFeaturesOn());
		break;
	case RouteProgressHudMenuAction::ResetPosition:
		g_routeProgressAbs = false;
		g_routeProgressX = 0;
		g_routeProgressY = 120;
		break;
	case RouteProgressHudMenuAction::Diagnostic: {
		char diagnostic[512]{};
		skeeto_nav::ProgressStats(diagnostic, sizeof diagnostic);
		ConEcho(diagnostic);
		break;
	}
	case RouteProgressHudMenuAction::ToggleSound:
		g_routeProgressSound = !g_routeProgressSound;
		break;
	case RouteProgressHudMenuAction::CycleMode:
		g_routeProgressMode = g_routeProgressMode == 1 ? 0 : 1;
		break;
	default:
		return true;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

