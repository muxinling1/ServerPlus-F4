#include "menu/pages/skeeto_help_debug_menu.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "ui_main/skeeto_mainui_layout_types.h"
#include "ui_main/skeeto_mainui_services.h"

bool HelpDebugMenuKey(int digit) {
	if (g_menuPage != kMenuPageHelpDebug) return false;

	if (digit == 0) {
		g_menuPage = 0;
		g_menuSub = 2;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const HelpDebugMenuItem* item = SinglePageMenuItemAt(kHelpDebugMenuItems, g_menuSub, digit);
	if (!item) return true;
	switch (item->action) {
	case HelpDebugMenuAction::ToggleDebugLog:
		if (g_debugLogLaunch) {
			EngClientCmd("play buttons/button10");
			return true;
		}
		g_optDebugLog = !g_optDebugLog;
		if (g_optDebugLog) {
			LogOpenIfEnabled();
			Log("menu: debugLog=1");
		} else {
			Log("menu: debugLog=0");
			LogClose();
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	case HelpDebugMenuAction::OpenDisclaimer:
		g_menuPage = kMenuPageDisclaimer;
		EngClientCmd("play buttons/button14");
		return true;
	case HelpDebugMenuAction::OpenDeveloperUrl:
		MainUiServicesOpen(0, kSkeetoDeveloperUrl);
		return true;
	case HelpDebugMenuAction::OpenOpenSourceUrl:
		MainUiServicesOpen(0, kSkeetoOpenSourceUrl);
		return true;
	case HelpDebugMenuAction::OpenSponsorUrl:
		MainUiServicesOpen(0, "https://github.com/regoists/Skeeto#%E8%B5%9E%E5%8A%A9--sponsor");
		return true;
	default:
		return true;
	}
}

bool DisclaimerMenuKey(int digit) {
	if (g_menuPage != kMenuPageDisclaimer) return false;

	if (digit == 0) {
		g_menuPage = kMenuPageHelpDebug;
		EngClientCmd("play buttons/button11");
	}
	return true;
}