#include "menu/pages/skeeto_audio_client_menu.h"
#include "settings/skeeto_clientux_settings.h"
#include "clientux/system/skeeto_screenfade_externs.h"
#include "bus/skeeto_proxy_bridge.h"

static bool AudioClientMenuKeyImpl(int digit, int dir);

bool AudioClientMenuAdjust(int direction) {
	if (g_menuPage == kMenuPageGunFeel) {
		if (MenuChoiceDigit()) AudioClientMenuKeyImpl(MenuChoiceDigit(), direction);
		return true;
	}
	return false;
}

bool AudioClientMenuKey(int digit) { return AudioClientMenuKeyImpl(digit, 0); }

static bool AudioClientMenuKeyImpl(int digit, int dir) {
	if (g_menuPage == kMenuPageGunFeel) {
		if (digit == 0) {
			g_menuPage = kMenuPageCombatVisual;
			g_menuSub = 1;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const GunFeelMenuItem* item = SinglePageMenuItemAt(kGunFeelMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case GunFeelMenuAction::ToggleEnabled:
			g_optGunFeel = !g_optGunFeel;
			if (g_optGunFeel) g_optClientDspLock = false;
			else GunFeelStop();
			break;
		case GunFeelMenuAction::CyclePreset:
			if (!dir) return MenuSelectChoice(digit);
			g_gunFeelPreset = MenuCycleWrap(g_gunFeelPreset, 0, 3, dir);
			break;
		case GunFeelMenuAction::AdjustGain:
			if (!dir) return MenuSelectChoice(digit);
			g_gunFeelGain = ClampAdd(g_gunFeelGain, dir * 5, 0, 100);
			break;
		default:
			return true;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageDspLock) {
		if (digit == 0) {
			g_menuPage = kMenuPageSoundVolume;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const DspLockMenuItem* item = SinglePageMenuItemAt(kDspLockMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case DspLockMenuAction::ToggleLock:
			g_optClientDspLock = !g_optClientDspLock;
			if (g_optClientDspLock) {
				g_optGunReverb = false;
				if (g_optGunFeel) GunFeelStop();
				g_optGunFeel = false;
			}
			Log("menu: clientDspLock=%d", g_optClientDspLock ? 1 : 0);
			break;
		case DspLockMenuAction::ToggleOff:
			g_optClientDspOff = !g_optClientDspOff;
			if (g_optClientDspLock)
				DspLockApplyOff(g_optClientDspOff);
			Log("menu: clientDspOff=%d", g_optClientDspOff ? 1 : 0);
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