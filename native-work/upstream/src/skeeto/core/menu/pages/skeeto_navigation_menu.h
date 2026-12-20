#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "navigation/skeeto_navigation.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

#include "hud/world/skeeto_route_progress_hud_externs.h"
#include "hud/world/skeeto_route_progress_hud.h"

static const UiTextEntry kNavUiLabels[] = {
	{UiId::NavLabel0, L"小地图显示"},
	{UiId::NavLabel1, L"小地图尺寸"},
	{UiId::NavLabel2, L"小地图半径（码）"},
	{UiId::NavLabel3, L"朝向跟随"},
	{UiId::NavLabel4, L"队友位置"},
	{UiId::NavLabel5, L"水平位置"},
	{UiId::NavLabel6, L"垂直位置"},
	{UiId::NavLabel7, L"不透明度"},
	{UiId::NavLabel8, L"路线导航"},
	{UiId::NavLabel9, L"安全屋候选"},
	{UiId::NavLabel10, L"物资显示"},
	{UiId::NavLabel11, L"物资显示半径（码）"},
	{UiId::NavLabel12, L"弹药堆"},
	{UiId::NavLabel13, L"胆汁瓶"},
	{UiId::NavLabel14, L"燃烧瓶"},
	{UiId::NavLabel15, L"止痛药"},
	{UiId::NavLabel16, L"急救包"},
	{UiId::NavLabel17, L"土制炸弹"},
	{UiId::NavLabel18, L"肾上腺素"},
	{UiId::NavLabel19, L"电击器"},
	{UiId::NavLabel20, L"激光升级"},
	{UiId::NavLabel21, L"全部武器物资"},
	{UiId::NavLabel22, L"未知武器"},
	{UiId::NavLabel23, L"AK 步枪"},
	{UiId::NavLabel24, L"M4 步枪"},
	{UiId::NavLabel25, L"军用狙击枪"},
	{UiId::NavLabel26, L"猎枪"},
	{UiId::NavLabel27, L"MAC 冲锋枪"},
	{UiId::NavLabel28, L"UZI 冲锋枪"},
	{UiId::NavLabel29, L"AWP 狙击枪"},
	{UiId::NavLabel30, L"Scout 狙击枪"},
	{UiId::NavLabel31, L"SCAR 步枪"},
	{UiId::NavLabel32, L"榴弹发射器"},
	{UiId::NavLabel33, L"M60 机枪"},
	{UiId::NavLabel34, L"手枪"},
	{UiId::NavLabel35, L"马格南手枪"},
	{UiId::NavLabel36, L"泵动霰弹枪"},
	{UiId::NavLabel37, L"铬合金霰弹枪"},
	{UiId::NavLabel38, L"自动霰弹枪"},
	{UiId::NavLabel39, L"SPAS 霰弹枪"},
	{UiId::NavLabel40, L"MP5 冲锋枪"},
	{UiId::NavLabel41, L"SG552 步枪"},
	{UiId::NavLabel42, L"近战武器"},
	{UiId::NavLabel43, L"电锯"},
	{UiId::NavLabel44, L"世界路线提示"},
	{UiId::NavLabel45, L"小地图与路线刷新率（FPS）"},
	{UiId::NavLabel46, L"小地图样式"},
	{UiId::NavLabel47, L"路线箭头颜色"},
	{UiId::NavLabel48, L"路线 HUD 横向位置"},
	{UiId::NavLabel49, L"路线 HUD 纵向位置"},
	{UiId::NavLabel50, L"小地图形状"},
	{UiId::NavLabel51, L"路线导航 HUD"},
	{UiId::NavLabel52, L"物资标记样式"},
	{UiId::RadarItem32, L"油桶"},
	{UiId::RadarItem33, L"烟花箱"},
	{UiId::RadarItem35, L"可乐"},
	{UiId::RadarItem36, L"侏儒"},
	{UiId::RadarItem37, L"高爆弹"},
	{UiId::RadarItem38, L"燃烧弹"},
	{UiId::NavHeightWindow, L"高度窗口（上下各）"},
};
static_assert(sizeof(kNavUiLabels)/sizeof(kNavUiLabels[0]) == skeeto_nav::kSettingCount, "navigation menu labels");
struct NavCategoryItem {
	UiId labelId;
	const wchar_t* fallback;
	int targetPage;
};
static constexpr NavCategoryItem kNavCategoryItems[] = {
	{UiId::NavDisplayRoot, L"[1] 小地图显示与布局 【进入设置】", kMenuPageNavDisplay},
	{UiId::NavRouteRoot, L"[2] 路线导航与安全屋 【进入设置】", kMenuPageNavRoute},
	{UiId::NavSuppliesRoot, L"[3] 物资类别筛选 【进入设置】", kMenuPageNavSupplies},
	{UiId::NavWeaponsRoot, L"[4] 具体枪械筛选 【进入设置】", kMenuPageNavWeapons},
};
static constexpr int NavCategoryItemCount() {
	return static_cast<int>(sizeof(kNavCategoryItems) / sizeof(kNavCategoryItems[0]));
}
static constexpr bool NavCategoryItemsUnique() {
	for (int i = 0; i < NavCategoryItemCount(); ++i)
		for (int j = i + 1; j < NavCategoryItemCount(); ++j)
			if (kNavCategoryItems[i].targetPage == kNavCategoryItems[j].targetPage) return false;
	return true;
}
static_assert(NavCategoryItemCount() == 4, "navigation root item count changed; review key mapping");
static_assert(NavCategoryItemsUnique(), "duplicate navigation root target page");
static constexpr int kNavDisplaySettings[] = {0, 50, 46, 45, 1, 2, 3, 4, 5, 6, 7, 52, -1, 59};
static_assert(kNavDisplaySettings[13] == skeeto_nav::kHeightWindowSetting);
static constexpr int kNavDisplayItemCount = (int)_countof(kNavDisplaySettings);
static constexpr int kNavRefreshSetting = 45;
static constexpr int kNavStyleSetting = 46;
static constexpr int kNavShapeSetting = 50;
static constexpr int kNavArrowColorSetting = 47;
static constexpr int kNavWorldHudSetting = 51;
static constexpr int kNavItemStyleSetting = 52;
extern int g_navMenuSel;
static const wchar_t* NavArrowColorName(int value) {
	static const UiTextEntry names[] = {
		{UiId::NavArrowColor0, L"青绿"}, {UiId::NavArrowColor1, L"绿色"}, {UiId::NavArrowColor2, L"黄色"},
		{UiId::NavArrowColor3, L"橙色"}, {UiId::NavArrowColor4, L"蓝色"}, {UiId::NavArrowColor5, L"紫色"},
		{UiId::NavArrowColor6, L"白色"},
	};
	value = value < 0 || value >= 7 ? 0 : value;
	return UiText(names[value].id, names[value].chinese);
}
static constexpr int kNavSuppliesFirstSetting = 10;
static constexpr int kNavSuppliesEndSetting = 22;
static constexpr int kNavBasicSupplyCount = kNavSuppliesEndSetting - kNavSuppliesFirstSetting;
static constexpr int kNavSupplyCount = kNavBasicSupplyCount + skeeto_nav::kExtraSupplyCount;
static constexpr int kNavWeaponsFirstSetting = 22;
static constexpr int kNavWeaponsEndSetting = 44;
static constexpr int NavMenuPageCount(int page) {
	if (page == kMenuPageNavDisplay) return MenuPageCountForItems(kNavDisplayItemCount);
	if (page == kMenuPageNavSupplies)
		return MenuPageCountForItems(kNavSupplyCount);
	if (page == kMenuPageNavWeapons)
		return MenuPageCountForItems(kNavWeaponsEndSetting - kNavWeaponsFirstSetting);
	return 1;
}
static_assert(MenuPageCountForItems(kNavSupplyCount) == 2,
	"navigation supply setting range should span two pages");
static_assert(MenuPageCountForItems(kNavWeaponsEndSetting - kNavWeaponsFirstSetting) == 3,
	"navigation weapon setting range should span three pages");
static int NavMenuSettingIndexForRow(int page, int sub, int row) {
	if (row < 0 || row >= kMenuItemsPerPage) return -1;
	switch (page) {
	case kMenuPageNavDisplay: {
		const int item = sub * kMenuItemsPerPage + row;
		return item >= 0 && item < kNavDisplayItemCount ? kNavDisplaySettings[item] : -1;
	}
	case kMenuPageNavRoute:
		if (row == 0) return 8;
		if (row == 1) return 9;
		if (row == 2) return 44;
		if (row == 4) return kNavArrowColorSetting;
		if (row == 5) return kNavWorldHudSetting;
		return -1;
	case kMenuPageNavSupplies: {
		const int item = sub * kMenuItemsPerPage + row;
		if (item < 0 || item >= kNavSupplyCount) return -1;
		return item < kNavBasicSupplyCount ? kNavSuppliesFirstSetting + item
			: skeeto_nav::kExtraSupplyFirst + item - kNavBasicSupplyCount;
	}
	case kMenuPageNavWeapons: {
		const int index = kNavWeaponsFirstSetting + sub * kMenuItemsPerPage + row;
		return index < kNavWeaponsEndSetting ? index : -1;
	}
	default: return -1;
	}
}
static int NavMenuPageRows(int page, int sub) {
	if (page == kMenuPageNavDisplay) { const int remaining = kNavDisplayItemCount - sub * kMenuItemsPerPage; return remaining > 0 ? (remaining < kMenuItemsPerPage ? remaining : kMenuItemsPerPage) : 0; }
	if (page == kMenuPageNavRoute) return 7;
	const int pageCount = NavMenuPageCount(page);
	if (sub < 0 || sub >= pageCount) return 0;
	const int count = page == kMenuPageNavSupplies ? kNavSupplyCount
		: page == kMenuPageNavWeapons ? kNavWeaponsEndSetting - kNavWeaponsFirstSetting : 0;
	const int remaining = count - sub * kMenuItemsPerPage;
	return remaining < kMenuItemsPerPage ? remaining : kMenuItemsPerPage;
}
static int NavMenuPageFirstSetting(int page, int sub) {
	if (page == kMenuPageNavDisplay) return -1;
	if (page == kMenuPageNavRoute) return 8;
	if (page == kMenuPageNavSupplies) return NavMenuSettingIndexForRow(page, sub, 0);
	if (page == kMenuPageNavWeapons) return kNavWeaponsFirstSetting + sub * kMenuItemsPerPage;
	return -1;
}
static bool NavMenuHasSettingSelection() {
	// Action rows and the direct minimap toggle are not adjusted with -/+.
	if (g_navMenuSel <= 0 || g_navMenuSel >= skeeto_nav::kSettingCount) return false;
	for (int row = 0; row < NavMenuPageRows(g_menuPage, g_menuSub); ++row)
		if (NavMenuSettingIndexForRow(g_menuPage, g_menuSub, row) == g_navMenuSel) return true;
	return false;
}
static int NavMenuStep(int index) {
	switch (index) {
	case 1: return 20; case 2: return 100; case 5: case 6: return 250;
	case 7: return 10; case 11: return 100; case kNavRefreshSetting: return 5;
	case skeeto_nav::kHeightWindowSetting: return 16; default: return 1;
	}
}
void NavMenuAdjust(int direction);


void NavMenuAdjust(int direction);
bool NavigationMenuKey(int digit);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void NavigationMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust,
	OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageNavigation && g_menuPage != kMenuPageNavDisplay
		&& g_menuPage != kMenuPageNavRoute && g_menuPage != kMenuPageNavSupplies
		&& g_menuPage != kMenuPageNavWeapons) return;
	wchar_t buf[192]{};

	const int rh = MenuDesignLineH() + 6;
const bool categoryRoot = g_menuPage == kMenuPageNavigation;
const int subN = MenuPageSubCount(g_menuPage);
const int rows = categoryRoot ? 5 : NavMenuPageRows(g_menuPage, g_menuSub);
const wchar_t* pageTitle = UiText(UiId::NavTitle, L"小地图导航与物资提示");
if (g_menuPage == kMenuPageNavDisplay) pageTitle = UiText(UiId::NavDisplayTitle, L"小地图显示与布局");
else if (g_menuPage == kMenuPageNavRoute) pageTitle = UiText(UiId::NavRouteTitle, L"路线导航与安全屋");
else if (g_menuPage == kMenuPageNavSupplies) {
	swprintf_s(buf, 192, UiText(UiId::NavSuppliesTitle, L"物资筛选（%d/%d）"), g_menuSub + 1, subN);
	pageTitle = buf;
} else if (g_menuPage == kMenuPageNavWeapons) {
	swprintf_s(buf, 192, UiText(UiId::NavWeaponsTitle, L"具体枪械筛选（%d/%d）"), g_menuSub + 1, subN);
	pageTitle = buf;
}
line(10, cTitle, pageTitle);
rule();
if (categoryRoot) {
	line(52, RGB(255, 220, 80), UiText(UiId::NavSourceCredit,
		L"源代码提供者：Ragdoll，已获得授权。Skeeto仅负责整合与一些优化。"));
	for (int i = 0; i < NavCategoryItemCount(); ++i) {
		const NavCategoryItem& item = kNavCategoryItems[i];
		wchar_t text[192]{};
		wcsncpy_s(text, _countof(text), UiText(item.labelId, item.fallback), _TRUNCATE);
		MenuRenumberItem(text, _countof(text), i + 1);
		line(52 + (i + 1) * rh, cText, text);
	}
} else {
	for (int row = 0; row < rows; ++row) {
		const int index = NavMenuSettingIndexForRow(g_menuPage, g_menuSub, row);
		if (index >= 0) {
			const int value = skeeto_nav::Get(index);
			const wchar_t* name = UiText(kNavUiLabels[index].id, kNavUiLabels[index].chinese);
			if (index == kNavArrowColorSetting)
				swprintf_s(buf, 192, UiText(UiId::NavArrowColorRow,
					L"[%d] %s [%s]"), row + 1, name, NavArrowColorName(value));
			else if (index == kNavShapeSetting)
				swprintf_s(buf, 192, L"[%d] %s [%s]", row + 1, name,
					UiText(value ? UiId::NavMapShapeSquare : UiId::NavMapShapeDisc,
						value ? L"方形" : L"圆盘"));
			else if (index == kNavStyleSetting)
				swprintf_s(buf, 192, L"[%d] %s [%s]", row + 1, name,
					value == 3 ? UiText(UiId::NavMapStyleBloom, L"星霓") :
					value == 2 ? UiText(UiId::NavMapStyleSurvey, L"测绘手稿") :
					UiText(value ? UiId::NavMapStyleTactical : UiId::NavMapStyleClassic,
						value ? L"战术夜视" : L"经典"));
			else if (index == kNavItemStyleSetting)
				swprintf_s(buf, 192, L"[%d] %s [%s]", row + 1, name,
					UiText(value ? UiId::NavItemStyleText : UiId::NavItemStyleIcon,
						value ? L"文字" : L"图标"));
			else if (skeeto_nav::Maximum(index) == 1)
				swprintf_s(buf, 192, L"[%d] %s %s", row + 1, name, onoff(value != 0));
			else if (index == 9 && value == 0)
				swprintf_s(buf, 192, UiText(UiId::NavAdjustAutoRow, L"[%d] %s [%s]"), row + 1, name, UiText(UiId::LanguageAuto, L"自动"));
			else
				swprintf_s(buf, 192, UiText(UiId::NavRefreshRow, L"[%d] %s [%d]"), row + 1, name, value);
			const bool choice = index == kNavArrowColorSetting || index == kNavShapeSetting
				|| index == kNavStyleSetting || index == kNavItemStyleSetting;
			const auto color = choice || skeeto_nav::Maximum(index) != 1
				? MenuAdjustLabel(buf, _countof(buf), g_navMenuSel == index, cAdjust)
				: col(value != 0);
			line(52 + row * rh, color, buf);
		} else if (g_menuPage == kMenuPageNavDisplay && g_menuSub == 1 && row == 3) {
			line(52 + row * rh, skeeto_nav::Enabled() ? cText : cMuted,
				UiText(UiId::NavEdit, L"[4] 编辑小地图位置"));
		} else if (g_menuPage == kMenuPageNavRoute && row == 3) {
			line(52 + row * rh, skeeto_nav::Active() ? cText : cMuted,
				UiText(UiId::NavReload, L"[4] 重新读取 NAV"));
		} else if (g_menuPage == kMenuPageNavRoute && row == 6) {
			line(52 + row * rh, skeeto_nav::Get(8) && skeeto_nav::Get(44) && skeeto_nav::Get(kNavWorldHudSetting) ? cText : cMuted,
				UiText(UiId::NavWorldEdit, L"[7] 调整路线提示 HUD 位置"));
		}
	}
}
const int statusY = 52 + rows * rh + 10;
swprintf_s(buf, 192, L"%s: %s", UiText(UiId::NavStatus, L"状态"), skeeto_nav::Status());
line(statusY, cHint, buf);
if (categoryRoot) {
	SurfWrapDesign(statusY + rh, cMuted,
		UiText(UiId::NavRootHint, L"小地图开关：skeeto_nav [0|1]。单独显示世界路线时，同时开启“路线导航”和“世界路线提示”即可；切换安全屋：skeeto_nav_goal（无参数循环，auto 恢复自动）"));
} else if (NavMenuHasSettingSelection()) {
	const wchar_t* selected = UiText(kNavUiLabels[g_navMenuSel].id, kNavUiLabels[g_navMenuSel].chinese);
	if (subN > 1)
		swprintf_s(buf, 192, UiText(UiId::NavAdjustPageHint, L"[-/+] 调整：%s    ←/→ 切换子页"), selected);
	else if (g_menuPage == kMenuPageNavDisplay)
		swprintf_s(buf, 192, UiText(UiId::NavDisplayHint, L"[-/+] 调整：%s    下一页编辑小地图位置"), selected);
	else
		swprintf_s(buf, 192, UiText(UiId::NavAdjustHint, L"[-/+] 调整：%s"), selected);
	line(statusY + rh, cMuted, buf);
} else {
	line(statusY + rh, cMuted, UiText(UiId::NavPageHint, L"选择一项进入或执行操作"));
}
if (g_menuPage == kMenuPageNavDisplay)
	line(statusY + 2 * rh, cHint, UiText(UiId::NavRefreshHint,
		L"默认 10 FPS，最高 120；控制小地图与世界路线提示的刷新，数值越高处理开销越大。"));
footerNav(); pageNav(subN);

}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void RouteProgressHudMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageRouteProgressHud)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::ProgressMenuTitle, L"战役完成度显示  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf); rule();
int y = 48;
const int lh = MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kRouteProgressHudMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kRouteProgressHudMenuItems[i].action) {
	case RouteProgressHudMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::ProgressMenuToggle, L"[1] 战役完成度显示 %s"), onoff(g_optRouteProgressHud));
		rowColor = col(g_optRouteProgressHud);
		break;
	case RouteProgressHudMenuAction::ResetPosition:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::ProgressResetPosition, L"[2] 复位位置"), _TRUNCATE);
		break;
	case RouteProgressHudMenuAction::Diagnostic:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::ProgressDiagnostic, L"[3] 输出进度诊断到控制台"), _TRUNCATE);
		break;
	case RouteProgressHudMenuAction::ToggleSound:
		swprintf_s(buf, 192, UiText(UiId::ProgressSound, L"[5] 阶段提示音 %s"), onoff(g_routeProgressSound));
		rowColor = col(g_routeProgressSound);
		break;
	case RouteProgressHudMenuAction::CycleMode:
		swprintf_s(buf, 192, UiText(UiId::ProgressDisplayMode, L"[4] 显示模式 [%s]"),
			g_routeProgressMode == 1 ? UiText(UiId::ProgressModeLive, L"实时常驻") : UiText(UiId::ProgressModeThreshold, L"阶段提示"));
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh;
	if (kRouteProgressHudMenuItems[i].action == RouteProgressHudMenuAction::Toggle) {
		y = SurfWrapDesign(y, cHint, UiText(UiId::ProgressMenuHint,
			L"    25 / 50 / 75 / 90% 每轮各提示一次，阶段提示显示 5 秒。按参考路线估算个人路程，中途开启从当时的位置起算，终章抵达目标区即算完成路程。"), MenuHintGap());
		line(y, cHint, UiText(UiId::ProgressMoveHint, L"    方向键调整位置，Shift 大步；当前显示 50% 演示提示。"));
		y += lh;
	}
}
line(y, cMuted, skeeto_nav::ProgressStatus());
footerNav();
}

bool RouteProgressHudMenuKey(int digit);

