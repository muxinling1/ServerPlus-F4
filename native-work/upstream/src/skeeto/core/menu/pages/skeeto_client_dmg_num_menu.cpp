#include "menu/pages/skeeto_client_dmg_num_menu.h"
#include "settings/skeeto_client_visual_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

int ClientDmgNumMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kClientDmgNumMenuItems));
}

static bool ClientDmgNumMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageClientDmgNum) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageWorldHud;
		g_menuSub = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const ClientDmgNumMenuItem* item = SinglePageMenuItemAt(kClientDmgNumMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case ClientDmgNumMenuAction::Toggle:
		g_optClientDmgNum = !g_optClientDmgNum;
		if (!g_optClientDmgNum) ClientUxDmgClearKind(false);
		break;
	case ClientDmgNumMenuAction::CycleSize:
	case ClientDmgNumMenuAction::CycleMotion:
		return MenuSelectChoice(digit);
	case ClientDmgNumMenuAction::CycleCritThresh:
		g_optClientDmgCritThresh = (g_optClientDmgCritThresh + 1) % kDmgCritThreshN;
		break;
	case ClientDmgNumMenuAction::CycleCritThresh2:
		g_optClientDmgCritThresh2 = (g_optClientDmgCritThresh2 + 1) % kDmgCritThresh2N;
		break;
	default:
		return false;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

static bool ClientDmgNumMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageClientDmgNum) return false;
	const auto* item = SinglePageMenuItemAt(kClientDmgNumMenuItems, g_menuSub, MenuChoiceDigit());
	if (!item) return true;
	if (item->action == ClientDmgNumMenuAction::CycleSize) {
		if (ClientDmgNumCycleSize(dir)) SaveSettings();
	} else if (item->action == ClientDmgNumMenuAction::CycleMotion) {
		g_dmgNumMotion = static_cast<DmgNumMotion>(MenuCycleWrap(static_cast<int>(g_dmgNumMotion),
			0, static_cast<int>(DmgNumMotion::Count) - 1, dir));
		SaveSettings();
		EngClientCmd("play buttons/button14");
	}
	return true;
}

bool ClientDmgNumMenuKey(int digit) {
	return ClientDmgNumMenuKeyImpl(digit);
}

bool ClientDmgNumMenuAdjust(int dir) {
	return ClientDmgNumMenuAdjustImpl(dir);
}