#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

#include "navigation/skeeto_navigation.h"
#include <atomic>
static const UiTextEntry kRadarUiLabels[] = {
	{UiId::RadarLabel0, L"物资雷达"}, {UiId::RadarLabel1, L"探测范围（米）"},
	{UiId::RadarLabel2, L"显示数量"}, {UiId::RadarLabel3, L"整体大小（%）"},
	{UiId::RadarLabel4, L"整体透明度（%）"}, {UiId::RadarLabel5, L"显示方向箭头"},
	{UiId::RadarLabel6, L"显示高度差"}, {UiId::RadarLabel7, L"旁观时显示"},
	{UiId::RadarLabel8, L"兼容特殊地图物资"}, {UiId::RadarLabel9, L"数字字体（0原版 1爱心 2猫耳）"},
	{UiId::RadarLabel10, L"武器行数上限"}, {UiId::RadarLabel11, L"武器列数"},
	{UiId::RadarLabel12, L"医疗分类"}, {UiId::RadarLabel13, L"投掷分类"},
	{UiId::RadarLabel14, L"武器分类"}, {UiId::RadarLabel15, L"图标透明度（%）"}
};
static_assert(sizeof(kRadarUiLabels) / sizeof(kRadarUiLabels[0]) == skeeto_nav::kRadarItemBase, "radar label table");
extern int g_radarMenuSel;
extern std::atomic_int g_radarEditRequest;
inline bool RadarMenuPage(int page) {
	return page == kMenuPageSupplyRadar || page == kMenuPageSupplyRadarItems
		|| page == kMenuPageSupplyRadarLayout;
}
inline bool RadarMenuItemEnabled(unsigned label) {
	if (label < 1 || label >= (unsigned)skeeto_nav::kRadarLabelCount
		|| !skeeto_nav::RadarItemSupported(label) || !skeeto_nav::RadarGet(skeeto_nav::kRadarItemBase + (int)label)) return false;
	// Medical / throwable / weapon labels also need their category switch; ammo, laser, gas can,
	// fireworks and the end safehouse are switched individually.
	const int category = label <= 4 ? 12 : label <= 7 ? 13 : label >= 11 && label <= 31 ? 14 : -1;
	return category < 0 || skeeto_nav::RadarGet(category) != 0;
}
inline int RadarMenuItemCount(bool enabledOnly) {
	if (!enabledOnly) return skeeto_nav::kRadarLabelCount - 1; // Labels 1..Count-1; unsupported entries remain visibly disabled.
	int count = 0;
	for (unsigned label = 1; label < (unsigned)skeeto_nav::kRadarLabelCount; ++label) if (RadarMenuItemEnabled(label)) ++count;
	return count;
}
inline int RadarMenuItemLabel(int sub, int row, bool enabledOnly) {
	if (row < 0 || row >= kMenuItemsPerPage) return -1;
	int slot = sub * kMenuItemsPerPage + row;
	for (unsigned label = 1; label < (unsigned)skeeto_nav::kRadarLabelCount; ++label) {
		if (enabledOnly && !RadarMenuItemEnabled(label)) continue;
		if (slot-- == 0) return (int)label;
	}
	return -1;
}

enum class RadarMenuAction : unsigned char {
	None,
	OpenItemFilter,
	OpenLayout,
	ResetLayout,
	ResetAll,
	PrintStatus,
};
struct RadarMainMenuItem {
	int settingIndex;
	RadarMenuAction action;
};
// Upstream-style 雷达 / 物品 / 界面 grouping, Skeeto numbered pages (max 9).
// No glow page. "调整图标位置" sits next to the master switch.
static constexpr RadarMainMenuItem kRadarMainMenuItems[] = {
	{0, RadarMenuAction::None}, {-1, RadarMenuAction::OpenLayout}, {1, RadarMenuAction::None},
	{2, RadarMenuAction::None}, {6, RadarMenuAction::None}, {5, RadarMenuAction::None},
	{7, RadarMenuAction::None}, {8, RadarMenuAction::None}, {-1, RadarMenuAction::OpenItemFilter},
	{3, RadarMenuAction::None}, {4, RadarMenuAction::None}, {15, RadarMenuAction::None},
	{9, RadarMenuAction::None}, {10, RadarMenuAction::None}, {11, RadarMenuAction::None},
	{12, RadarMenuAction::None}, {13, RadarMenuAction::None}, {14, RadarMenuAction::None},
	{-1, RadarMenuAction::ResetLayout}, {-1, RadarMenuAction::ResetAll}, {-1, RadarMenuAction::PrintStatus},
};
static constexpr int RadarMainMenuItemCount() {
	return static_cast<int>(sizeof(kRadarMainMenuItems) / sizeof(kRadarMainMenuItems[0]));
}
static constexpr int RadarMainMenuPageCount() {
	return MenuPageCountForItems(RadarMainMenuItemCount());
}
static constexpr bool RadarMainMenuItemsValid() {
	if (RadarMainMenuItemCount() != 21
		|| RadarMainMenuPageCount() != 3
		|| kRadarMainMenuItems[0].settingIndex != 0
		|| kRadarMainMenuItems[1].action != RadarMenuAction::OpenLayout
		|| kRadarMainMenuItems[8].action != RadarMenuAction::OpenItemFilter
		|| kRadarMainMenuItems[11].settingIndex != 15
		|| kRadarMainMenuItems[18].action != RadarMenuAction::ResetLayout
		|| kRadarMainMenuItems[19].action != RadarMenuAction::ResetAll
		|| kRadarMainMenuItems[20].action != RadarMenuAction::PrintStatus) return false;
	return true;
}
static_assert(RadarMainMenuItemsValid(), "radar main menu order and actions must stay aligned");
inline const RadarMainMenuItem* RadarMainMenuItemAt(int subpage, int row) {
	if (subpage < 0 || row < 0 || row >= kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + row;
	return index < RadarMainMenuItemCount() ? &kRadarMainMenuItems[index] : nullptr;
}
inline int RadarMainMenuPageRows(int subpage) {
	if (subpage < 0 || subpage >= RadarMainMenuPageCount()) return 0;
	const int remaining = RadarMainMenuItemCount() - subpage * kMenuItemsPerPage;
	return remaining < kMenuItemsPerPage ? remaining : kMenuItemsPerPage;
}
inline int RadarMenuSettingIndex(int page, int sub, int row) {
	if (row < 0 || row >= kMenuItemsPerPage) return -1;
	if (page == kMenuPageSupplyRadar) {
		const RadarMainMenuItem* item = RadarMainMenuItemAt(sub, row);
		return item ? item->settingIndex : -1;
	}
	if (page == kMenuPageSupplyRadarItems) {
		const int label = RadarMenuItemLabel(sub, row, false);
		return label > 0 && skeeto_nav::RadarItemSupported((unsigned)label) ? skeeto_nav::kRadarItemBase + label : -1;
	}
	return -1;
}
void RadarMenuChanged();
bool RadarMenuAdjust(int direction);
void RadarConsoleStatus();
void RadarMenuBeginEdit(unsigned label);


bool SupplyRadarMenuKey(int digit);

extern bool g_optSupplyRadar;

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void SupplyRadarMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!RadarMenuPage(g_menuPage)) return;
	wchar_t buf[192]{};
	const int rh = MenuDesignLineH() + 6;
const int pages = MenuPageSubCount(g_menuPage);
const wchar_t* title = g_menuPage == kMenuPageSupplyRadarItems ? UiText(UiId::RadarItemsTitle,L"物资雷达 - 物品")
	: g_menuPage == kMenuPageSupplyRadarLayout ? UiText(UiId::RadarLayoutTitle,L"物资雷达 - 位置调节")
	: g_menuPage == kMenuPageSupplyRadar && g_menuSub == 0 ? UiText(UiId::RadarTitle,L"物资雷达 - 雷达")
	: g_menuPage == kMenuPageSupplyRadar && g_menuSub == 1 ? UiText(UiId::RadarUiTitle,L"物资雷达 - 界面")
	: UiText(UiId::RadarTitle,L"物资雷达");
swprintf_s(buf, 192, L"%s (%d/%d)", title, g_menuSub + 1, pages);
line(10, cTitle, buf); rule();
int rowsY = 52;
if (g_menuPage == kMenuPageSupplyRadar && g_menuSub == 0)
	rowsY = SurfWrapDesign(rowsY, RGB(255,220,80), UiText(UiId::RadarCredit,
		L"源代码提供by Ragdoll，Skeeto仅负责整合与优化。"), MenuHintGap()) + 8;
{
	for (int row = 0; row < kMenuItemsPerPage; ++row) {
		const int y = rowsY + row * rh;
		const RadarMainMenuItem* mainItem = g_menuPage == kMenuPageSupplyRadar
			? RadarMainMenuItemAt(g_menuSub, row) : nullptr;
		if (g_menuPage == kMenuPageSupplyRadar && !mainItem) break;
		const int index = mainItem ? mainItem->settingIndex : RadarMenuSettingIndex(g_menuPage, g_menuSub, row);
		if (index >= 0) {
			const wchar_t* name = index < skeeto_nav::kRadarItemBase ? UiText(kRadarUiLabels[index].id, kRadarUiLabels[index].chinese)
				: skeeto_nav::RadarItemName((unsigned)(index - skeeto_nav::kRadarItemBase));
			const int value = skeeto_nav::RadarGet(index);
			const bool toggle = skeeto_nav::RadarMaximum(index) == 1;
			if (toggle) swprintf_s(buf, 192, L"[%d] %s %s", row + 1, name, onoff(value != 0));
			else swprintf_s(buf, 192, UiText(UiId::RadarAdjustRow,L"[%d] %s [%d]  - / + 调节"), row + 1, name, value);
			line(y, toggle ? col(value != 0) : cAdjust, buf);
		} else if (g_menuPage == kMenuPageSupplyRadarItems || g_menuPage == kMenuPageSupplyRadarLayout) {
			const int label = RadarMenuItemLabel(g_menuSub, row, g_menuPage == kMenuPageSupplyRadarLayout);
			if (label < 0) break;
			swprintf_s(buf, 192, g_menuPage == kMenuPageSupplyRadarLayout
				? UiText(UiId::RadarLayoutRow,L"[%d] %s 【进入设置】")
				: UiText(UiId::RadarUnsupportedRow,L"[%d] %s [不支持]"), row + 1, skeeto_nav::RadarItemName((unsigned)label));
			line(y, g_menuPage == kMenuPageSupplyRadarLayout && g_optSupplyRadar ? cText : cMuted, buf);
		} else if (mainItem) {
			const wchar_t* label = UiText(UiId::RadarFilterEntry, L"[9] 物品 【进入设置】");
			COLORREF labelColor = cText;
			switch (mainItem->action) {
			case RadarMenuAction::OpenItemFilter:
				break;
			case RadarMenuAction::OpenLayout:
				label = UiText(UiId::RadarLayoutEntry, L"[2] 调整图标位置 【进入设置】");
				labelColor = g_optSupplyRadar ? cText : cMuted;
				break;
			case RadarMenuAction::ResetLayout:
				label = UiText(UiId::RadarResetLayout, L"[1] 恢复默认布局");
				break;
			case RadarMenuAction::ResetAll:
				label = UiText(UiId::RadarResetSettings, L"[2] 恢复全部默认设置（关闭雷达）");
				break;
			case RadarMenuAction::PrintStatus:
				label = UiText(UiId::RadarStatusAction, L"[3] 输出状态到控制台");
				break;
		case RadarMenuAction::None:
				break;
			default:
				label = L"";
				labelColor = cMuted;
				break;
			}
		wcsncpy_s(buf, _countof(buf), label, _TRUNCATE);
		MenuRenumberItem(buf, _countof(buf), row + 1);
		line(y, labelColor, buf);
		}
	}
	const int rowCount = g_menuPage == kMenuPageSupplyRadar
		? RadarMainMenuPageRows(g_menuSub) : kMenuItemsPerPage;
	int y = rowsY + rowCount * rh + 10;
	swprintf_s(buf, 192, L"%s: %s", UiText(UiId::NavStatus,L"状态"), skeeto_nav::RadarStatus());
	line(y, cHint, buf);
	if (g_menuPage == kMenuPageSupplyRadarLayout && !RadarMenuItemCount(true))
		line(y + rh, cMuted, UiText(UiId::RadarLayoutEmpty,L"没有开启的物品，请先打开分类与单品筛选。"));
	else SurfWrapDesign(y + rh, cMuted, UiText(UiId::RadarPageHint,L"数字键选择；数值用 - / + 调节；左右键翻页。雷达独立开关，受 Skeeto HUD 隐藏控制。"), MenuHintGap());
}
pageNav(pages);
footerNav();

}
