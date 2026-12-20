#include "menu/pages/skeeto_supply_radar_menu.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"

int g_radarMenuSel = 0;
std::atomic_int g_radarEditRequest{-1};

void RadarMenuChanged() {
	g_optSupplyRadar = skeeto_nav::RadarEnabled();
	if (!g_optSupplyRadar) g_radarEditRequest.store(-1, std::memory_order_release);
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	MenuMarkDirty();
}

bool RadarMenuAdjust(int direction) {
	if (!RadarMenuPage(g_menuPage)) return false;
	bool selected = false;
	for (int row = 0; row < kMenuItemsPerPage; ++row)
		if (RadarMenuSettingIndex(g_menuPage, g_menuSub, row) == g_radarMenuSel) selected = true;
	if (!selected || g_radarMenuSel < 0) return false;
	const int index = g_radarMenuSel, value = skeeto_nav::RadarGet(index);
	const int step = index == 1 || index == 3 || index == 4 || index == 15 ? 5 : 1;
	const int maximum = skeeto_nav::RadarMaximum(index);
	skeeto_nav::RadarSet(index, maximum == 1 ? !value
		: index == 9 ? (value + direction + maximum + 1) % (maximum + 1)
		: ClampAdd(value, direction * step, skeeto_nav::RadarMinimum(index), maximum));
	RadarMenuChanged();
	return true;
}

void RadarConsoleStatus() {
	wchar_t text[320]{};
	swprintf_s(text, 320, UiText(UiId::RadarConsoleStatus, L"[Skeeto] 物资雷达: %s; 范围=%d米; 状态=%s"),
		g_optSupplyRadar ? UiText(UiId::RadarConsoleOn, L"开启") : UiText(UiId::RadarConsoleOff, L"关闭"),
		skeeto_nav::RadarGet(1), skeeto_nav::RadarStatus());
	char utf8[1280]{};
	if (WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8), nullptr, nullptr)) ConEcho(utf8);
	if (g_optSupplyRadar) {
		char stats[400]{};
		if (skeeto_nav::RadarStats(stats, sizeof(stats))) ConEcho(stats);
	}
}

void RadarMenuBeginEdit(unsigned label) {
	if (!g_optSupplyRadar || !RadarMenuItemEnabled(label)) return;
	MenuForceClose();
	g_radarEditRequest.store((int)label, std::memory_order_release);
}

bool SupplyRadarMenuKey(int digit) {
	if (!RadarMenuPage(g_menuPage)) return false;
	if (digit == 0) {
		if (g_menuPage == kMenuPageSupplyRadar) {
			g_menuPage = 0;
			g_menuSub = 1;
			g_menuPagePrev = 0;
		} else {
			g_menuPage = kMenuPageSupplyRadar;
			g_menuSub = 0; // filter and layout both open from the radar page
			g_menuPagePrev = kMenuPageSupplyRadar;
		}
		g_radarMenuSel = RadarMenuSettingIndex(g_menuPage, g_menuSub, 0);
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (g_menuPage == kMenuPageSupplyRadar) {
		const RadarMainMenuItem* item = RadarMainMenuItemAt(g_menuSub, digit - 1);
		if (!item) {
			EngClientCmd("play buttons/button14");
			return true;
		}
		g_radarMenuSel = item->settingIndex;
		if (item->settingIndex >= 0) {
			if (skeeto_nav::RadarMaximum(item->settingIndex) == 1) RadarMenuAdjust(+1);
		} else {
			switch (item->action) {
			case RadarMenuAction::OpenItemFilter:
				g_menuPage = kMenuPageSupplyRadarItems;
				g_menuSub = 0;
				break;
			case RadarMenuAction::OpenLayout:
				if (g_optSupplyRadar) {
					g_menuPage = kMenuPageSupplyRadarLayout;
					g_menuSub = 0;
				}
				break;
			case RadarMenuAction::ResetLayout:
				for (int i = skeeto_nav::kRadarLayoutBase; i < skeeto_nav::kRadarSettingCount; ++i)
					skeeto_nav::RadarSet(i, (i - skeeto_nav::kRadarLayoutBase) % 4 == 3 ? 100 : 0);
				RadarMenuChanged();
				break;
			case RadarMenuAction::ResetAll:
				skeeto_nav::RadarResetDefaults();
				RadarMenuChanged();
				break;
			case RadarMenuAction::PrintStatus:
				RadarConsoleStatus();
				break;
			case RadarMenuAction::None:
				break;
			}
		}
		EngClientCmd("play buttons/button14");
		return true;
	}
	const int index = RadarMenuSettingIndex(g_menuPage, g_menuSub, digit - 1);
	g_radarMenuSel = index;
	if (index >= 0 && skeeto_nav::RadarMaximum(index) == 1) RadarMenuAdjust(+1);
	else if (index < 0 && g_menuPage == kMenuPageSupplyRadarLayout) {
		const int label = RadarMenuItemLabel(g_menuSub, digit - 1, true);
		if (label > 0) RadarMenuBeginEdit((unsigned)label);
	}
	EngClientCmd("play buttons/button14");
	return true;
}
