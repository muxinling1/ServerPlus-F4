#include "menu/pages/skeeto_last_music_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool LastMusicMenuAdjust(int direction) {
	if (g_menuPage != kMenuPageLastMusic) return false;
	LastMusicAdjustSelected(direction);
	return true;
}

bool LastMusicMenuKey(int digit) {
	if (g_menuPage != kMenuPageLastMusic) return false;

	if (digit == 0) {
		g_menuPage = kMenuPageSkeetoScript;
		g_menuSub = 1;
		return true;
	}
	const LastMusicMenuItem* item = SinglePageMenuItemAt(kLastMusicMenuItems, g_menuSub, digit);
	if (!item) return false;
	LastMusicApplyMenuAction(item->action);
	SaveSettings();
	MenuMarkDirty();
	return true;
}