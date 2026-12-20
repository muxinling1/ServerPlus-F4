#include "menu/pages/skeeto_safe_music_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool SafeMusicMenuAdjust(int direction) {
	if (g_menuPage != kMenuPageSafeMusic) return false;
	SafeMusicAdjustVolume(direction * SafeMusicOptions().volumeStep);
	return true;
}

bool SafeMusicMenuKey(int digit) {
	if (g_menuPage != kMenuPageSafeMusic && g_menuPage != kMenuPageSafeMusicList) return false;

	if (digit == 0) {
		g_menuPage = g_menuPage == kMenuPageSafeMusicList ? kMenuPageSafeMusic : 9;
		g_menuSub = 0;
		SafeMusicLeaveMenu();
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (g_menuPage == kMenuPageSafeMusicList) {
		const int index = SafeMusicTrackIndexAt(g_menuSub, digit);
		if (index >= 0) {
			SafeMusicSelectTrack(index);
			g_menuPage = kMenuPageSafeMusic;
			g_menuSub = 0;
			SaveSettings();
			EngClientCmd("play buttons/button14");
		}
		return true;
	}
	const SafeMusicMenuItem* item = SinglePageMenuItemAt(kSafeMusicMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case SafeMusicMenuAction::OpenTrackList:
		g_menuPage = kMenuPageSafeMusicList;
		g_menuSub = 0;
		break;
	default:
		break;
	}
	SafeMusicApplyMenuAction(item->action);
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}