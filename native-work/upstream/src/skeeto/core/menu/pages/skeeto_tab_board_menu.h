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

#include "tab/skeeto_tab_board.h"
#include "settings/skeeto_chapstats_settings.h"
#include "chapstats/skeeto_chapstats_lifecycle.h"
#include "chapstats/skeeto_chapstats_event_state.h"
#include "menu/pages/skeeto_tab_board_menu_externs.h"
#include "tab/skeeto_tab_board_state.h"
#include "tab/skeeto_tab_input.h"
enum class TabBoardMenuAction : unsigned char {
	Toggle, AdjustScale, OpenStyle, ToggleSiStatus, CycleMaxRows, ToggleResScale, RestoreTab, BindTabSkeeto,
	BindTabVanilla,
};
struct TabBoardMenuItem { TabBoardMenuAction action; UiId label; const wchar_t* chinese; int targetPage; const char* binding; };
inline constexpr TabBoardMenuItem kTabBoardMenuItems[] = {
	{TabBoardMenuAction::Toggle, UiId::TabBoardToggle, L"[1] TAB 计分面板 HUD %s", -1, nullptr},
	{TabBoardMenuAction::AdjustScale, UiId::TabBoardScaleRow, L"[2] 整体大小 【%d%%】", -1, nullptr},
	{TabBoardMenuAction::OpenStyle, UiId::PanelStyleEntry, L"[%d] 面板样式 【进入设置】", kMenuPageTabBoardStyle, nullptr},
	{TabBoardMenuAction::ToggleSiStatus, UiId::TabBoardSiStatusRow, L"[4] 显示特感状态 %s", -1, nullptr},
	{TabBoardMenuAction::CycleMaxRows, UiId::TabBoardMaxRowsRow, L"[5] 最大显示人数 【%d】", -1, nullptr},
	{TabBoardMenuAction::ToggleResScale, UiId::TabBoardResScaleRow, L"[6] 分辨率自适应 %s", -1, nullptr},
	{TabBoardMenuAction::RestoreTab, UiId::TabBoardRestoreTab, L"[7] 恢复 TAB 为原版计分板", -1, "+showscores"},
	{TabBoardMenuAction::BindTabSkeeto, UiId::TabBoardBindTab, L"[8] TAB 单击 Skeeto、双击原版", -1, "+skeeto_tab"},
	{TabBoardMenuAction::BindTabVanilla, UiId::TabBoardBindVanillaTab, L"[9] TAB 单击原版、双击 Skeeto", -1, "+skeeto_tab_vanilla"},
};
static_assert(_countof(kTabBoardMenuItems) == 9 && _countof(kTabBoardMenuItems) <= kMenuItemsPerPage,
	"TAB board HUD settings must stay within one numbered page");

enum class ChapStatsMenuAction : unsigned char {
	ToggleEnabled, ToggleScore, CycleLayout, OpenScoreHud, OpenStyle, OpenSize, OpenDisplay, CyclePageDuration,
};
struct ChapStatsMenuItem { ChapStatsMenuAction action; UiId label; const wchar_t* chinese; int targetPage; };
inline constexpr ChapStatsMenuItem kChapStatsMenuItems[] = {
	{ChapStatsMenuAction::ToggleEnabled, UiId::ChapStatsToggle, L"[1] 章节结算面板 HUD %s", -1},
	{ChapStatsMenuAction::ToggleScore, UiId::ChapStatsScoreRow, L"[2] 评分系统 %s", -1},
	{ChapStatsMenuAction::CycleLayout, UiId::ChapStatsLayoutRow, L"[3] 排版 【%s】", -1},
	{ChapStatsMenuAction::OpenScoreHud, UiId::ChapStatsScoreHudEntry, L"[4] 评分变化 HUD 【进入设置】", kMenuPageChapStatsScoreHud},
	{ChapStatsMenuAction::OpenStyle, UiId::PanelStyleEntry, L"[%d] 面板样式 【进入设置】", kMenuPageChapStatsStyle},
	{ChapStatsMenuAction::OpenSize, UiId::ChapStatsSizeEntry, L"[6] 整体大小与分辨率自适应 【进入设置】", kMenuPageChapStatsSize},
	{ChapStatsMenuAction::OpenDisplay, UiId::ChapStatsDisplayEntry, L"[7] 统计页、显示人数与过图显示 【进入设置】", kMenuPageChapStatsDisplay},
	{ChapStatsMenuAction::CyclePageDuration, UiId::ChapStatsPageSecRow, L"[8] 轮播时长 【%d 秒】", -1},
};
static_assert(_countof(kChapStatsMenuItems) == 8 && _countof(kChapStatsMenuItems) <= kMenuItemsPerPage,
	"chapter stats settings must stay within one numbered page");

enum class ChapStatsSizeMenuAction : unsigned char { AdjustScale, ToggleResolutionScale };
struct ChapStatsSizeMenuItem { ChapStatsSizeMenuAction action; UiId label; const wchar_t* chinese; };
inline constexpr ChapStatsSizeMenuItem kChapStatsSizeMenuItems[] = {
	{ChapStatsSizeMenuAction::AdjustScale, UiId::ChapStatsScaleRow, L"[1] 整体大小 【%d%%】  `-`/`=`"},
	{ChapStatsSizeMenuAction::ToggleResolutionScale, UiId::ChapStatsResScaleRow, L"[2] 分辨率自适应 %s"},
};
static_assert(_countof(kChapStatsSizeMenuItems) == 2 && _countof(kChapStatsSizeMenuItems) <= kMenuItemsPerPage,
	"chapter stats size settings must stay within one numbered page");

enum class ChapStatsDisplayMenuAction : unsigned char {
	CycleRows, CycleView, ToggleOverview, ToggleKills, ToggleDamage,
	ToggleSpecialInfected, ToggleTeam, ToggleSpecial,
};
struct ChapStatsDisplayMenuItem { ChapStatsDisplayMenuAction action; UiId label; const wchar_t* chinese; };
inline constexpr ChapStatsDisplayMenuItem kChapStatsDisplayMenuItems[] = {
	{ChapStatsDisplayMenuAction::CycleRows, UiId::ChapStatsRowsRow, L"[1] 显示人数 【%d】"},
	{ChapStatsDisplayMenuAction::CycleView, UiId::ChapStatsViewRow, L"[2] 过图显示 【%s】"},
	{ChapStatsDisplayMenuAction::ToggleOverview, UiId::ChapStatsOverviewRow, L"[3] 评分总览页 %s"},
	{ChapStatsDisplayMenuAction::ToggleKills, UiId::ChapStatsKillsRow, L"[4] 击杀与爆头页 %s"},
	{ChapStatsDisplayMenuAction::ToggleDamage, UiId::ChapStatsDmgRow, L"[5] Tank/Witch伤害贡献页 %s"},
	{ChapStatsDisplayMenuAction::ToggleSpecialInfected, UiId::ChapStatsSiRow, L"[6] 特感细分页 %s"},
	{ChapStatsDisplayMenuAction::ToggleTeam, UiId::ChapStatsTeamRow, L"[7] 团队贡献页 %s"},
	{ChapStatsDisplayMenuAction::ToggleSpecial, UiId::ChapStatsSpecDisplayRow, L"[8] 特殊操作页 %s"},
};
static_assert(_countof(kChapStatsDisplayMenuItems) == 8 && _countof(kChapStatsDisplayMenuItems) <= kMenuItemsPerPage,
	"chapter stats display settings must stay within one numbered page");

enum class ChapStatsScoreHudMenuAction : unsigned char { ToggleEnabled, AdjustScale, ResetPosition };
struct ChapStatsScoreHudMenuItem { ChapStatsScoreHudMenuAction action; UiId label; const wchar_t* chinese; };
inline constexpr ChapStatsScoreHudMenuItem kChapStatsScoreHudMenuItems[] = {
	{ChapStatsScoreHudMenuAction::ToggleEnabled, UiId::ChapStatsScoreHudToggle, L"[1] 评分变化 HUD %s"},
	{ChapStatsScoreHudMenuAction::AdjustScale, UiId::ChapStatsScoreHudScaleRow, L"[2] 整体大小 【%d%%】  `-`/`=`"},
	{ChapStatsScoreHudMenuAction::ResetPosition, UiId::ChapStatsScoreHudReset, L"[3] 复位位置（原始位置）"},
};
static_assert(_countof(kChapStatsScoreHudMenuItems) == 3 && _countof(kChapStatsScoreHudMenuItems) <= kMenuItemsPerPage,
	"chapter score HUD settings must stay within one numbered page");



inline bool TabBoardHubMenuPage(int page) {
	return page == kMenuPageTabBoard || page == kMenuPageTabBoardStyle
		|| page == kMenuPageChapStats || page == kMenuPageChapStatsStyle
		|| page == kMenuPageChapStatsSize || page == kMenuPageChapStatsDisplay
		|| page == kMenuPageChapStatsScoreHud;
}

bool TabBoardHubMenuKey(int digit);
bool TabBoardHubMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void TabBoardHubMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!TabBoardHubMenuPage(g_menuPage)) return;
	wchar_t buf[192]{};
	if (g_menuPage == kMenuPageTabBoard) {

swprintf_s(buf, 192, UiText(UiId::TabBoardSetupTitle, L"TAB 计分面板 HUD 设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
const bool doneLive = g_tbCmdDone && g_tbCmdDoneUntil && (LONG)(GetTickCount() - g_tbCmdDoneUntil) < 0;
const wchar_t* done = UiText(UiId::TabBoardCmdDone, L"【已执行】");
y = SurfWrapDesign(y, cHint,
	UiText(UiId::TabBoardSetupHint, L"在游戏中打开本页时，屏幕中央会用本局实时数据预览面板。"), MenuHintGap());
y += 4;
for (int i = 0; i < SinglePageMenuItemCount(kTabBoardMenuItems); ++i) {
	const int digit = i + 1;
	const auto& row = kTabBoardMenuItems[i];
	COLORREF rowColor = cText;
	switch (row.action) {
	case TabBoardMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), onoff(TabBoardEnabled()));
		rowColor = col(TabBoardEnabled());
		break;
	case TabBoardMenuAction::AdjustScale:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), TabBoardDisplay().scale);
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	case TabBoardMenuAction::OpenStyle:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), digit);
		break;
	case TabBoardMenuAction::ToggleSiStatus:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), onoff(TabBoardDisplay().showSpecialStatus));
		rowColor = col(TabBoardDisplay().showSpecialStatus);
		break;
	case TabBoardMenuAction::CycleMaxRows:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), TabBoardDisplay().maxRows);
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	case TabBoardMenuAction::ToggleResScale:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), onoff(TabBoardDisplay().resolutionScale));
		rowColor = col(TabBoardDisplay().resolutionScale);
		break;
	case TabBoardMenuAction::RestoreTab:
	case TabBoardMenuAction::BindTabSkeeto:
	case TabBoardMenuAction::BindTabVanilla:
		swprintf_s(buf, 192, L"%s%s", UiText(row.label, row.chinese),
			doneLive && g_tbCmdDone == digit ? done : L"");
		rowColor = doneLive && g_tbCmdDone == digit ? RGB(120, 220, 140) : cText;
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh;
	switch (row.action) {
	case TabBoardMenuAction::Toggle:
		y = SurfWrapDesign(y, cHint, UiText(UiId::TabBoardBindHint,
			L"    在「编辑按键」中可分别绑定单击显示 Skeeto、双击显示原版，或单击显示原版、双击显示 Skeeto；也可用下面的选项直接绑定 TAB。面板关闭或隐藏全部 HUD 时，按键回退为原版计分板。卸载前用 [7] 恢复 TAB。"), MenuHintGap());
		break;
	case TabBoardMenuAction::ToggleSiStatus:
		y = SurfWrapDesign(y, cHint, UiText(UiId::TabBoardSiStatusHint,
			L"    开：战役也列出存活的 AI 特感；对抗显示感染者的类型、血量与状态。关：对抗只列真人感染者的名字、延迟与击杀，战役不列特感。"), MenuHintGap());
		break;
	case TabBoardMenuAction::ToggleResScale:
		y = SurfWrapDesign(y, cHint, UiText(UiId::TabBoardResScaleHint,
			L"    本面板单独按屏幕高度缩放（默认开）。与自定义 HUD 总开关互不叠加：总开关开时共用同一套比例，关时本项仍可单独放大。"), MenuHintGap());
		break;
	case TabBoardMenuAction::BindTabVanilla:
		y = SurfWrapDesign(y, cHint, UiText(UiId::TabBoardDataHint,
			L"    击杀数来自客户端收到的事件，每回合清零，中途进服前的击杀不计；延迟来自 PlayerResource，人机显示 BOT。头像向 Steam 请求并缓存，首次可能稍后出现。"), MenuHintGap());
		break;
	default:
		break;
	}
}
footerNav();

	} else if (g_menuPage == kMenuPageChapStats) {

swprintf_s(buf, 192, UiText(UiId::ChapStatsSetupTitle, L"章节结算面板 HUD 设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint,
	UiText(UiId::ChapStatsSetupHint, L"普通章节过关时冻结本章统计，在过图画面显示；新章节开始后自动关闭。终章、救援离开和团灭重开的那次尝试不结算。在游戏中打开本页可预览。"), MenuHintGap());
y += 2;
for (int i = 0; i < SinglePageMenuItemCount(kChapStatsMenuItems); ++i) {
	const int digit = i + 1;
	const auto& row = kChapStatsMenuItems[i];
	COLORREF rowColor = cText;
	switch (row.action) {
	case ChapStatsMenuAction::ToggleEnabled:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), onoff(g_chapStatsSettings.enabled));
		rowColor = col(g_chapStatsSettings.enabled);
		break;
	case ChapStatsMenuAction::ToggleScore:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), onoff(g_chapStatsSettings.score));
		rowColor = col(g_chapStatsSettings.score);
		break;
	case ChapStatsMenuAction::CycleLayout: {
		const wchar_t* layLab = UiText(UiId::ChapStatsLayoutCards, L"角色卡");
		switch (g_chapStatsSettings.layout) {
		case 0: layLab = UiText(UiId::ChapStatsLayoutTable, L"横表"); break;
		case 2: layLab = UiText(UiId::ChapStatsLayoutTactical, L"战术简报"); break;
		case 3: layLab = UiText(UiId::ChapStatsLayoutGrid, L"档案卡阵列"); break;
		case 4: layLab = UiText(UiId::ChapStatsLayoutArcade, L"街机排行榜"); break;
		default: break;
		}
		swprintf_s(buf, 192, UiText(row.label, row.chinese), layLab);
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	}
	case ChapStatsMenuAction::OpenScoreHud:
		wcsncpy_s(buf, _countof(buf), UiText(row.label, row.chinese), _TRUNCATE);
		break;
	case ChapStatsMenuAction::OpenStyle:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), digit);
		break;
	case ChapStatsMenuAction::OpenSize:
		wcsncpy_s(buf, _countof(buf), UiText(row.label, row.chinese), _TRUNCATE);
		break;
	case ChapStatsMenuAction::OpenDisplay:
		wcsncpy_s(buf, _countof(buf), UiText(row.label, row.chinese), _TRUNCATE);
		break;
	case ChapStatsMenuAction::CyclePageDuration:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), g_chapStatsSettings.pageSec);
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf); y += lh;
}
footerNav();

	} else if (g_menuPage == kMenuPageChapStatsSize) {

swprintf_s(buf, 192, UiText(UiId::ChapStatsSizeTitle, L"章节结算面板 · 大小设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf); rule();
int y = 48;
const int lh = MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kChapStatsSizeMenuItems); ++i) {
	const int digit = i + 1;
	const auto& row = kChapStatsSizeMenuItems[i];
	COLORREF rowColor = cAdjust;
	switch (row.action) {
	case ChapStatsSizeMenuAction::AdjustScale:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), g_chapStatsSettings.scale);
		break;
	case ChapStatsSizeMenuAction::ToggleResolutionScale:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), onoff(g_chapStatsSettings.resScale));
		rowColor = col(g_chapStatsSettings.resScale);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf); y += lh;
}
footerNav();

	} else if (g_menuPage == kMenuPageChapStatsDisplay) {

swprintf_s(buf, 192, UiText(UiId::ChapStatsDisplayTitle, L"章节结算面板 · 显示设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf); rule();
int y = 48;
const int lh = MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kChapStatsDisplayMenuItems); ++i) {
	const int digit = i + 1;
	const auto& row = kChapStatsDisplayMenuItems[i];
	bool* setting = nullptr;
	const wchar_t* label = nullptr;
	COLORREF rowColor = cText;
	switch (row.action) {
	case ChapStatsDisplayMenuAction::CycleRows:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), g_chapStatsSettings.maxRows);
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	case ChapStatsDisplayMenuAction::CycleView: {
		const wchar_t* viewLab = g_chapStatsSettings.view == 1
			? UiText(UiId::ChapStatsViewSelf, L"仅自己")
			: (g_chapStatsSettings.view == 2 ? UiText(UiId::ChapStatsViewNone, L"不显示")
				: UiText(UiId::ChapStatsViewAll, L"全部"));
		swprintf_s(buf, 192, UiText(row.label, row.chinese), viewLab);
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	}
	case ChapStatsDisplayMenuAction::ToggleOverview:
		setting = &g_chapStatsSettings.overview;
		label = UiText(row.label, row.chinese);
		rowColor = g_chapStatsSettings.score ? col(*setting) : cMuted;
		break;
	case ChapStatsDisplayMenuAction::ToggleKills:
		setting = &g_chapStatsSettings.kills;
		label = UiText(row.label, row.chinese); rowColor = col(*setting); break;
	case ChapStatsDisplayMenuAction::ToggleDamage:
		setting = &g_chapStatsSettings.damage;
		label = UiText(row.label, row.chinese); rowColor = col(*setting); break;
	case ChapStatsDisplayMenuAction::ToggleSpecialInfected:
		setting = &g_chapStatsSettings.specialInfected;
		label = UiText(row.label, row.chinese); rowColor = col(*setting); break;
	case ChapStatsDisplayMenuAction::ToggleTeam:
		setting = &g_chapStatsSettings.team;
		label = UiText(row.label, row.chinese); rowColor = col(*setting); break;
	case ChapStatsDisplayMenuAction::ToggleSpecial:
		setting = &g_chapStatsSettings.special;
		label = UiText(row.label, row.chinese); rowColor = col(*setting); break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	if (setting) swprintf_s(buf, 192, label, onoff(*setting));
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf); y += lh;
}
SurfWrapDesign(y, cHint, UiText(UiId::ChapStatsPagesHint,
	L"隐藏统计页会移除其评分：击杀页负责普感/Tank/Witch击杀，伤害页按对Tank/Witch造成的伤害计分，特感页负责六种普通特感（含各自爆头分）；团队贡献与特殊页分别计分。总览页只控制显示。"), MenuHintGap());
footerNav();

	} else if (g_menuPage == kMenuPageChapStatsScoreHud) {

swprintf_s(buf, 192, UiText(UiId::ChapStatsScoreHudSetupTitle, L"评分变化 HUD 设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint,
	UiText(UiId::ChapStatsScoreHudHint, L"逐次显示加减分原因，包括特感种类和击杀附加分；本章总分使用章节评分规则。"), MenuHintGap());
const bool prereq = g_chapStatsSettings.enabled && g_chapStatsSettings.score;
const COLORREF toggleColor = prereq ? col(g_chapStatsSettings.scoreHud) : cMuted;
for (int i = 0; i < SinglePageMenuItemCount(kChapStatsScoreHudMenuItems); ++i) {
	const int digit = i + 1;
	const auto& row = kChapStatsScoreHudMenuItems[i];
	COLORREF rowColor = cText;
	switch (row.action) {
	case ChapStatsScoreHudMenuAction::ToggleEnabled:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), onoff(g_chapStatsSettings.scoreHud));
		rowColor = toggleColor;
		break;
	case ChapStatsScoreHudMenuAction::AdjustScale:
		swprintf_s(buf, 192, UiText(row.label, row.chinese), g_chapStatsSettings.scoreHudScale);
		rowColor = cAdjust;
		break;
	case ChapStatsScoreHudMenuAction::ResetPosition:
		line(y, RGB(180, 220, 255), UiText(UiId::ChapStatsScoreHudMoveHint,
			L"    方向键移动位置（按住连移，Shift 大步）。打开本页时显示位置预览。"));
		y += lh;
		wcsncpy_s(buf, _countof(buf), UiText(row.label, row.chinese), _TRUNCATE);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf); y += lh;
	if (row.action == ChapStatsScoreHudMenuAction::ToggleEnabled && !prereq)
		y = SurfWrapDesign(y, RGB(255, 80, 80),
			UiText(UiId::ChapStatsScoreHudPrereqHint, L"    先开启章节结算面板 HUD 和评分系统；在此之前，本 HUD 不采集也不显示分数变化。"), MenuHintGap());
}
footerNav();

	} else if (g_menuPage == kMenuPageTabBoardStyle || g_menuPage == kMenuPageChapStatsStyle) {

// Shared style page body (TAB board / chapter stats); the panel previews
// with the edited style in the screen center while in game.
const bool tab = g_menuPage == kMenuPageTabBoardStyle;
const PanelStyle& st = tab ? TabBoardDisplay().style : g_chapStatsSettings.style;
swprintf_s(buf, 192, tab ? UiText(UiId::PanelStyleTitleTab, L"TAB 计分面板 - 面板样式  v%s")
	: UiText(UiId::PanelStyleTitleChap, L"章节结算面板 - 面板样式  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint,
	UiText(UiId::PanelStyleHint, L"改动立即保存。在游戏中打开本页时，屏幕中央用实时数据预览面板。"), MenuHintGap());
y += 4;
swprintf_s(buf, 192, UiText(UiId::PanelStyleBgRow, L"[1] 背景颜色 【%s】"), PanelStyleBgName(st.bg));
line(y, cText, buf); y += lh;
swprintf_s(buf, 192, UiText(UiId::PanelStyleAlphaRow, L"[2] 背景不透明度 【%d%%】"), st.alpha);
line(y, cText, buf); y += lh;
swprintf_s(buf, 192, UiText(UiId::PanelStyleAccentRow, L"[3] 强调 / 高亮色 【%s】"), PanelStyleAccentName(st.accent));
line(y, cText, buf); y += lh;
swprintf_s(buf, 192, UiText(UiId::PanelStyleTextRow, L"[4] 文字颜色 【%s】"), PanelStyleTextName(st.text));
line(y, cText, buf); y += lh;
swprintf_s(buf, 192, UiText(UiId::PanelStyleBorderRow, L"[5] 边框 【%s】"), PanelStyleBorderName(st.border));
line(y, cText, buf); y += lh;
swprintf_s(buf, 192, UiText(UiId::PanelStyleZebraRow, L"[6] 行斑马纹 %s"), onoff(st.zebra));
line(y, col(st.zebra), buf); y += lh;
line(y, cText, UiText(UiId::PanelStyleReset, L"[7] 恢复默认样式")); y += lh;
{
	wchar_t hint[320]{};
	swprintf_s(hint, 320, UiText(UiId::PanelStyleCustomHint,
		L"    强调色用于顶边、表头和当前页签，高亮色用于最佳值和自己那一行。选「自定义」后，在控制台输入 %hs R G B 设置面板底色（每项 0–255，当前 %d %d %d）；开启斑马纹时，隔行会自动加亮或压暗。"),
		tab ? "skeeto_tab_board_bg_rgb" : "skeeto_chapter_stats_bg_rgb", st.cr, st.cg, st.cb);
	y = SurfWrapDesign(y, cHint, hint, MenuHintGap());
}
footerNav();

	}

}
