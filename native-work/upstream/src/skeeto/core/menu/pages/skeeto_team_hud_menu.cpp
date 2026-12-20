#include "menu/pages/skeeto_team_hud_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

int TeamHealthMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kTeamHealthMenuItems));
}

static bool TeamHealthMenuKeyImpl(int digit, int dir) {
	if (g_menuPage != kMenuPageTeamHealth) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const TeamHealthMenuItem* item = SinglePageMenuItemAt(kTeamHealthMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case TeamHealthMenuAction::Toggle:
			g_optTeamHud = !g_optTeamHud;
			break;
		case TeamHealthMenuAction::CycleMoveTarget:
			if (!dir && g_teamHudShow != kTeamHudShowSelf) return MenuSelectChoice(digit);
			if (g_teamHudShow == kTeamHudShowSelf)
				g_teamHudSel = kTeamHudSelSelf;
			else
				g_teamHudSel = MenuCycleWrap(g_teamHudSel, 0, kTeamHudSelSelf, dir);
			break;
		case TeamHealthMenuAction::CycleStyle:
			if (!dir) return MenuSelectChoice(digit);
			g_teamHudStyle = MenuCycleWrap(g_teamHudStyle, 0, kTeamHudStyleCount - 1, dir);
			break;
		case TeamHealthMenuAction::AdjustScale:
			if (!dir) return MenuSelectChoice(digit);
			g_teamHudScale = ClampAdd(g_teamHudScale, dir * kTeamHudScaleStep, kTeamHudScaleMin, kTeamHudScaleMax);
			break;
		case TeamHealthMenuAction::AdjustFont:
			if (!dir) return MenuSelectChoice(digit);
			g_teamHudFont = ClampAdd(g_teamHudFont, dir * kHudFontStep, kTeamHudFontMin, kTeamHudFontMax);
			g_teamFontPx = 0;
			break;
		case TeamHealthMenuAction::ResetAllPositions:
			TeamHudResetPos();
			Log("menu: teamhud pos reset (incl self)");
			break;
		case TeamHealthMenuAction::CycleShow:
			g_teamHudShow = MenuCycleWrap(g_teamHudShow, kTeamHudShowAll, kTeamHudShowSelf);
			if (g_teamHudShow == kTeamHudShowSelf)
				g_teamHudSel = kTeamHudSelSelf;
			break;
		case TeamHealthMenuAction::CycleMaxOthers:
			if (g_teamHudShow == kTeamHudShowSelf)
				return true;
			if (!dir) return MenuSelectChoice(digit);
			g_teamHudMaxOthers = ClampAdd(g_teamHudMaxOthers, dir, 1, kTeamHudCardMax);
			break;
		default:
			return true;
		}
		if (g_teamHudSel < 0) g_teamHudSel = 0;
		if (g_teamHudSel > kTeamHudSelSelf) g_teamHudSel = kTeamHudSelSelf;
		TeamHudClampStyleScale();
		SaveSettings();
		Log("menu: teamhud=%d show=%d maxOthers=%d sel=%d style=%d scale=%d font=%d self=%d,%d",
			g_optTeamHud ? 1 : 0, g_teamHudShow, g_teamHudMaxOthers, g_teamHudSel, g_teamHudStyle, g_teamHudScale, g_teamHudFont,
			g_selfHudX, g_selfHudY);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

bool TeamHudMenuKey(int digit) {
	if (TeamHealthMenuKeyImpl(digit, 0)) return true;
	return false;
}

bool TeamHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageTeamHealth) return false;
	if (MenuChoiceDigit()) TeamHealthMenuKeyImpl(MenuChoiceDigit(), dir);
	return true;
}
