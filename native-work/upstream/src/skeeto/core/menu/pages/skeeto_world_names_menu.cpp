#include "menu/pages/skeeto_world_names_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_proxy_bridge.h"


static void TeamWorldNamesAdjustSize(int delta) {
	g_teamWorldNamesSize = ClampAdd(g_teamWorldNamesSize, delta < 0 ? -2 : 2, 12, 22);
	SaveSettings();
}

bool WorldNamesMenuKey(int digit) {
	if (g_menuPage != kMenuPageWorldNamesColor) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageWorldHud;
		g_menuSub = 2;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const WorldNamesMenuItem* item = SinglePageMenuItemAt(kWorldNamesMenuItems, g_menuSub, digit);
	if (!item) return true;
	switch (item->action) {
	case WorldNamesMenuAction::ToggleVisible:
		g_optTeamWorldNames = !g_optTeamWorldNames;
		SaveSettings();
		break;
	case WorldNamesMenuAction::CycleColor: {
		int next = 0;
		if (g_teamWorldNamesColor == RGB(210, 235, 255)) next = 1;
		else for (int i = 0; i < kSurvivorGlowPaletteCount; ++i)
			if (g_teamWorldNamesColor == kSurvivorGlowPalette[i]) { next = (i + 2) % (kSurvivorGlowPaletteCount + 1); break; }
		g_teamWorldNamesColor = next == 0 ? RGB(210, 235, 255) : kSurvivorGlowPalette[next - 1];
		SaveSettings();
		break;
	}
	case WorldNamesMenuAction::AdjustSize:
		TeamWorldNamesAdjustSize(1);
		break;
	case WorldNamesMenuAction::ResetStyle:
		g_teamWorldNamesColor = RGB(210, 235, 255);
		g_teamWorldNamesSize = 14;
		SaveSettings();
		break;
	default:
		return true;
	}
	EngClientCmd("play buttons/button14");
	return true;
}

bool WorldNamesMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageWorldNamesColor) return false;
	TeamWorldNamesAdjustSize(dir);
	return true;
}
