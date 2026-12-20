#include "ui_main/skeeto_ui_main_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool MainUiSetupMenuKey(int digit) {
	if (g_menuPage != kMenuPageMainMenuUi) return false;

	if (digit == 0) {
		g_menuPage = kMenuPageGameUi;
		g_menuSub = 0;
		return true;
	}
	if (digit >= 1 && digit <= MainUiSetupItemCount()) {
	const MainUiSetupItem& item = kMainUiSetupItems[digit - 1];
	switch (item.action) {
	case MainUiSetupAction::ToggleEnabled:
		MainUiSetEnabled(!g_optMainMenuUi);
		break;
	case MainUiSetupAction::CycleAccent:
		g_mainUiAccent = (g_mainUiAccent + 1) % 6;
		MainUiSettingsChanged();
		break;
	case MainUiSetupAction::ShowHome:
		if (g_mainUiMenuContext.load(std::memory_order_acquire)) {
			g_mainUiRequest.store(1, std::memory_order_release);
			MenuForceClose();
		}
		break;
	case MainUiSetupAction::UseNative:
		if (g_mainUiMenuContext.load(std::memory_order_acquire)) {
			MainUiUseNative();
			MenuForceClose();
		}
		break;
	case MainUiSetupAction::ToggleFixedShortcuts:
		g_mainUiShortcuts.fixed = !g_mainUiShortcuts.fixed;
		MainUiInvalidateBindings();
		g_mainUiHotkeySeed = true;
		MainUiSettingsChanged();
		break;
		}
	}
	return true;
}
