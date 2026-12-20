#include "menu/pages/skeeto_throw_notice_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

int ThrowNoticeHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kThrowNoticeHudMenuItems));
}

static bool ThrowNoticeHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageThrowNoticeHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const ThrowNoticeHudMenuItem* item = SinglePageMenuItemAt(kThrowNoticeHudMenuItems, g_menuSub, digit);
	if (!item || item->action != ThrowNoticeHudMenuAction::Toggle) return false;
	g_optThrowNoticeHud = !g_optThrowNoticeHud;
	if (!g_optThrowNoticeHud) {
		ThrowNoticeHudClear();
		ThrowNoticeHudResetProjectiles();
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

bool ThrowNoticeHudMenuKey(int digit) {
	return ThrowNoticeHudMenuKeyImpl(digit);
}