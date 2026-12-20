#include "menu/pages/skeeto_platform_menu.h"
#include "bus/skeeto_proxy_bridge.h"

bool PlatformMenuKey(int digit) {
	if (g_menuPage == kMenuPageBackItems) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript; g_menuSub = 1;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (digit < 1 || digit > kMenuItemsPerPage) return true;
		const int item = digit - 1;
		if (item < 0 || item >= ClientBackItemMenuItemCount()) return true;
		bool& setting = ClientUxBackItemSetting(item);
		setting = !setting;
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageNecolaStartup) {
		if (digit == 0) {
			g_menuPage = kMenuPageRoot; g_menuSub = 1;
			g_menuPagePrev = kMenuPageRoot;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const NecolaStartupMenuItem* item = SinglePageMenuItemAt(kNecolaStartupMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case NecolaStartupMenuAction::ToggleAutoload:
			g_optNecolaAutoload = !g_optNecolaAutoload;
			break;
		default:
			return true;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	return false;
}