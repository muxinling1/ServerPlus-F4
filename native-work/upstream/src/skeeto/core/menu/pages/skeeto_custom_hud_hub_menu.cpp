#include "menu/pages/skeeto_custom_hud_hub_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool CustomHudHubMenuKey(int digit) {
	const auto page = HudSuiteLookup(g_menuPage);
	if (page.items) {
		if (digit == 0) {
			g_menuPage = page.parent;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
		} else if (digit > 0 && digit <= page.count) {
			const auto& item = page.items[digit-1];
			if (item.targetPage >= 0) g_menuPage = item.targetPage;
			else {
				if (item.part < 0)
					g_hudSuite = g_hudSuite == page.suite ? HudSuite::Off : page.suite;
				else
					HudSuiteMask(page.suite) ^= 1 << item.part;
				SaveSettings();
			}
			MenuMarkDirty();
			EngClientCmd("play buttons/button14");
		}
		return true;
	}
	if (g_menuPage == kMenuPageHudSteamAvatars) {
		if (digit == 0) {
			g_menuPage = kMenuPageCustomHudHub;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
		} else if (digit >= 1 && digit <= (int)_countof(kHudSteamAvatarMenuItems)) {
			bool& enabled = *kHudSteamAvatarMenuItems[digit - 1].enabled;
			enabled = !enabled;
			SaveSettings();
			MenuMarkDirty();
			EngClientCmd("play buttons/button14");
		}
		return true;
	}
	if (g_menuPage != kMenuPageCustomHudHub) return false;
	if (digit == 0) {
		g_menuPage = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (digit < 1 || digit > kCustomHudMenuItemsPerPage) return false;
	const int displayIndex = g_menuSub * kCustomHudMenuItemsPerPage + (digit - 1);
	if (displayIndex < 0 || displayIndex >= CustomHudMenuItemCount()) return false;
	const CustomHudMenuItem& item = kCustomHudMenu[displayIndex];
	switch (item.action) {
	case CustomHudMenuAction::ReloadUi:
		g_sktUiReloadRequest = true;
		EngClientCmd("play buttons/button14");
		return true;
	case CustomHudMenuAction::ReloadVideoMode:
		g_sktUiVideoRequest = true;
		EngClientCmd("play buttons/button14");
		return true;
	case CustomHudMenuAction::ToggleHideAllCustomHud:
		g_optHideAllCustomHud = !g_optHideAllCustomHud;
		SaveSettings();
		Log("menu: hideAllCustomHud=%d", g_optHideAllCustomHud ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return true;
	case CustomHudMenuAction::TogglePauseSampling:
		g_optPauseSampling = !g_optPauseSampling;
		SaveSettings();
		Log("menu: pauseSampling=%d", g_optPauseSampling ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return true;
	case CustomHudMenuAction::AdjustNudgeStep:
		return MenuSelectChoice(digit);
	case CustomHudMenuAction::ToggleHudResolutionScale:
		g_optHudResolutionScale = !g_optHudResolutionScale;
		HudRefreshResolutionScale();
		SaveSettings();
		Log("menu: hudResolutionScale=%d pct=%d", g_optHudResolutionScale ? 1 : 0, g_hudResolutionScalePct);
		EngClientCmd("play buttons/button14");
		return true;
	case CustomHudMenuAction::OpenSettings:
	case CustomHudMenuAction::OpenTabBoard:
	case CustomHudMenuAction::OpenChapterStats:
		g_menuPage = item.targetPage;
		EngClientCmd("play buttons/button14");
		return true;
	default:
		return false;
	}
}
