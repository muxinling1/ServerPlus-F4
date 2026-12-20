#include "ui_esc/skeeto_ui_esc_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool EscUiSetupMenuKey(int digit) {
	if (g_menuPage != kMenuPageEscMenuUi) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageGameUi;
		g_menuSub = 0;
		return true;
	}
	const int escIndex = g_menuSub * kMenuItemsPerPage + digit - 1;
	if (digit < 1 || escIndex < 0 || escIndex >= (int)_countof(kEscUiSetupItems)) return true;
	const auto action = kEscUiSetupItems[escIndex].action;
	switch (action) {
	case EscUiSetupAction::Remember:
		g_optSktCvarRemember = !g_optSktCvarRemember;
		if (g_optSktCvarRemember) {
			g_sktCvarPinsLoaded = false;
			SktCvarEnsureLoaded();
			g_sktCvarSaveAt = GetTickCount();
		}
		SaveSettings();
		break;
	case EscUiSetupAction::Clear:
		SktCvarClearPins();
		break;
	default:
		EscUiApplySetup(action);
		break;
	}
	return true;
}