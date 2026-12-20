#include "menu/pages/skeeto_cf_feedback_menu.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_runtime.h"

bool CfFeedbackMenuKey(int digit) {
	if (g_menuPage != kMenuPageCfFeedback) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageHitFeedback;
		g_menuSub = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const CfFeedbackMenuItem* item = CfFeedbackMenuItemAt(g_menuSub, digit);
	if (!item) return true;
	if (!CfFeedbackImmediateAction(item->action))
		return MenuSelectChoice(digit);
	switch (item->action) {
	case CfFeedbackMenuAction::Enabled: {
		static int lastMode = 1;
		if (g_cfFeedbackMode) {
			lastMode = g_cfFeedbackMode;
			CfFeedbackSetMode(0);
		} else {
			CfFeedbackSetMode(lastMode);
		}
		break;
	}
	case CfFeedbackMenuAction::Mode:
		if (!g_cfFeedbackMode) return true;
		CfFeedbackSetMode(g_cfFeedbackMode == 1 ? 2 : 1);
		break;
	case CfFeedbackMenuAction::Scope:
		g_cfFeedbackScope = (g_cfFeedbackScope + 1) % 3;
		break;
	case CfFeedbackMenuAction::Defense:
		g_cfDefense = !g_cfDefense;
		break;
	case CfFeedbackMenuAction::Preview:
		CfFeedbackPreview();
		return true;
	case CfFeedbackMenuAction::Reset:
		CfFeedbackResetLayout();
		break;
	default:
		break;
	}
	SaveSettings();
	MenuMarkDirty();
	EngClientCmd("play buttons/button14");
	return true;
}

bool CfFeedbackMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageCfFeedback) return false;
	const int digit = MenuChoiceDigit();
	if (digit <= 0) return true;
	const CfFeedbackMenuItem* item = CfFeedbackMenuItemAt(g_menuSub, digit);
	if (!item || CfFeedbackImmediateAction(item->action)) return true;
	int* v = CfFeedbackValuePtr(item->action);
	if (!v) return true;
	const bool pos = CfFeedbackIsPosition(item->action);
	*v = ClampAdd(*v, dir * (pos ? 1 : 5), pos ? 0 : 30, pos ? 100 : 250);
	SaveSettings();
	MenuMarkDirty();
	return true;
}
