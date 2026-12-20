#include "menu/pages/skeeto_cf_xhair_menu.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_runtime.h"

static CfXhairField CfXhairFieldForAction(CfXhairMenuAction action) {
	switch (action) {
	case CfXhairMenuAction::Color: return CfXhairField::Color;
	case CfXhairMenuAction::Size: return CfXhairField::Size;
	case CfXhairMenuAction::Gap: return CfXhairField::Gap;
	case CfXhairMenuAction::ShotgunGap: return CfXhairField::ShotgunGap;
	case CfXhairMenuAction::ShotgunRing: return CfXhairField::ShotgunRing;
	case CfXhairMenuAction::Length: return CfXhairField::Length;
	default: return CfXhairField::Thick;
	}
}

bool CfXhairMenuKey(int digit) {
	if (g_menuPage != kMenuPageCfCrosshair) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageCrosshairHub;
		g_menuSub = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const CfXhairMenuItem* item = CfXhairMenuItemAt(g_menuSub, digit);
	if (!item) return true;
	if (!CfXhairImmediateAction(item->action))
		return MenuSelectChoice(digit);
	switch (item->action) {
	case CfXhairMenuAction::Toggle: CfXhairToggle(); break;
	case CfXhairMenuAction::Style: CfXhairCycleStyle(); break;
	case CfXhairMenuAction::HitArt: CfXhairToggleArt(); break;
	case CfXhairMenuAction::HitTime: CfXhairCycleHold(); break;
	case CfXhairMenuAction::Reset: CfXhairReset(); break;
	default: break;
	}
	SaveSettings();
	MenuMarkDirty();
	EngClientCmd("play buttons/button14");
	return true;
}

bool CfXhairMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageCfCrosshair) return false;
	const int digit = MenuChoiceDigit();
	if (digit <= 0) return true;
	const CfXhairMenuItem* item = CfXhairMenuItemAt(g_menuSub, digit);
	if (!item || CfXhairImmediateAction(item->action)) return true;
	CfXhairAdjustField(CfXhairFieldForAction(item->action), dir < 0 ? -1 : 1);
	SaveSettings();
	MenuMarkDirty();
	EngClientCmd("play buttons/button14");
	return true;
}
