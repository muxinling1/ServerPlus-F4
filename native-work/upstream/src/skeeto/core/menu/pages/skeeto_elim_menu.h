#pragma once
#include "hud/satellite/skeeto_elim_hud.h"
#include "settings/skeeto_elim_hud_settings.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include "bus/skeeto_host.h"
#include <Windows.h>

enum class ElimHudMenuAction : unsigned char {
	Toggle, CycleMode, AdjustScale, CycleLang, CyclePreset, OpenLineSettings, ResetCounts, CycleNumStyle, CycleTankMode,
	ToggleTexture,
};
struct ElimHudMenuItem { ElimHudMenuAction action; };
inline constexpr ElimHudMenuItem kElimHudMenuItems[] = {
	{ElimHudMenuAction::Toggle}, {ElimHudMenuAction::CycleMode}, {ElimHudMenuAction::AdjustScale},
	{ElimHudMenuAction::CycleLang}, {ElimHudMenuAction::CyclePreset}, {ElimHudMenuAction::OpenLineSettings},
	{ElimHudMenuAction::ResetCounts}, {ElimHudMenuAction::CycleNumStyle}, {ElimHudMenuAction::ToggleTexture},
	{ElimHudMenuAction::CycleTankMode},
};

enum class InstrumentHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition, ToggleTexture };
struct InstrumentHudMenuItem { InstrumentHudMenuAction action; };
inline constexpr InstrumentHudMenuItem kSpeedMenuItems[] = {
	{InstrumentHudMenuAction::Toggle}, {InstrumentHudMenuAction::AdjustScale}, {InstrumentHudMenuAction::ResetPosition},
	{InstrumentHudMenuAction::ToggleTexture},
};
inline constexpr InstrumentHudMenuItem kRoundTimerMenuItems[] = {
	{InstrumentHudMenuAction::Toggle}, {InstrumentHudMenuAction::AdjustScale}, {InstrumentHudMenuAction::ResetPosition},
	{InstrumentHudMenuAction::ToggleTexture},
};
static_assert(_countof(kSpeedMenuItems) == 4 && _countof(kRoundTimerMenuItems) == 4,
	"speed/timer HUD pages must stay within one numbered page");

int ElimHudMenuPageCount();
const wchar_t* ElimHudMenuModeLabel();

bool ElimHudMenuKey(int digit);
bool ElimHudLinesMenuKey(int digit);
bool SpeedHudMenuKey(int digit);
bool RoundTimerHudMenuKey(int digit);
bool ElimHudMenuAdjust(int dir);
bool SpeedHudMenuAdjust(int dir);
bool RoundTimerHudMenuAdjust(int dir);

template <class Line, class Rule, class Footer, class PageNav>
void ElimHudMenuPaint(Line line, Rule rule, Footer footer, PageNav pageNav, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageElimHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_08a19485, L"击杀统计 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 52;
	const int lh = MenuDesignLineH();
	const int begin = g_menuSub * kMenuItemsPerPage;
	for (int i = begin; i < begin + kMenuItemsPerPage && i < (int)_countof(kElimHudMenuItems); ++i) {
		const int digit = i - begin + 1;
		COLORREF rowColor = cText;
		switch (kElimHudMenuItems[i].action) {
		case ElimHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_9014f626, L"[1] 显示击杀 HUD %s"), MenuOnOff(g_optElim));
			rowColor = MenuToggleRgb(g_optElim);
			break;
		case ElimHudMenuAction::CycleMode:
			swprintf_s(buf, 192, UiText(UiId::Text_32ae4c6e, L"[2] 统计模式 【%s】"), ElimHudMenuModeLabel());
			break;
		case ElimHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_164c26c2, L"[3] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
				g_elimScale, g_elimFont);
			rowColor = cAdjust;
			break;
		case ElimHudMenuAction::CycleLang:
			swprintf_s(buf, 192, UiText(UiId::Text_8787808f, L"[4] 语言 【%s】"),
				g_elimLang == 2 ? UiText(UiId::LanguageFollow, L"跟随界面") :
				(g_elimLang == 1 ? UiText(UiId::LanguageChinese, L"中文") : UiText(UiId::LanguageEnglish, L"英文")));
			break;
		case ElimHudMenuAction::CyclePreset:
			swprintf_s(buf, 192, UiText(UiId::Text_d52dca2c, L"[5] 显示 【%s】"), ElimPresetName());
			break;
		case ElimHudMenuAction::OpenLineSettings:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_755ff728, L"[6] 单独开关 【进入设置】"), _TRUNCATE);
			break;
		case ElimHudMenuAction::ResetCounts:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_60bfbf12, L"[7] 清零当前计数"), _TRUNCATE);
			break;
		case ElimHudMenuAction::CycleNumStyle:
			swprintf_s(buf, 192, UiText(UiId::Text_37102588, L"[8] 数字显示 【%s】"), ElimNumStyleName());
			break;
		case ElimHudMenuAction::CycleTankMode:
			swprintf_s(buf, 192, UiText(UiId::ElimTankModeRow, L"[9] Tank计数模式 【%s】"), ElimTankModeName());
			break;
		case ElimHudMenuAction::ToggleTexture:
			swprintf_s(buf, 192, UiText(UiId::MateAlertStyle, L"[2] 显示样式 【%s】"),
				g_elimTexture ? UiText(UiId::MateAlertStyleTexture, L"贴图")
					: UiText(UiId::MateAlertStyleDraw, L"游戏内绘制"));
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh;
		switch (kElimHudMenuItems[i].action) {
		case ElimHudMenuAction::Toggle:
			y = SurfWrapDesign(y, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			break;
		case ElimHudMenuAction::CycleMode:
			y = SurfWrapDesign(y, cHint, UiText(UiId::Text_efb06600, L"    章节不重置：回大厅清零"), MenuHintGap());
			y = SurfWrapDesign(y, cHint, UiText(UiId::Text_0894695c, L"    持久化存储：跨地图和游戏重启保留，仅由 [7] 手动清零"), MenuHintGap());
			y = SurfWrapDesign(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"), MenuHintGap());
			break;
		case ElimHudMenuAction::OpenLineSettings:
			y = SurfWrapDesign(y, cHint, UiText(UiId::Text_918d713b, L"    精简/完整是快捷预设；单独开关可只留某几项"), MenuHintGap());
			break;
		case ElimHudMenuAction::CycleNumStyle:
			y = SurfWrapDesign(y, cHint, UiText(UiId::Text_647967c8, L"    持久化计数会越攒越大；用缩写可让面板宽度不再随位数变化"), MenuHintGap());
			break;
		default:
			break;
		}
	}
	pageNav(ElimHudMenuPageCount());
	footer();
}

template <class Line, class Rule, class Footer>
void ElimHudLinesMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cHint) {
	if (g_menuPage != kMenuPageElimLines) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_8274a558, L"击杀 HUD 单独开关  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	line(48, cHint, UiText(UiId::Text_8feedcb0, L"关掉的项不画在 HUD 上，计数仍累计。"));
	for (int i = 0; i < kElimLineCount; ++i) {
		const bool on = ElimLineOn(i);
		wchar_t row[96]{};
		ElimFormatLine(i, row, 96);
		swprintf_s(buf, 192, L"[%d] %s  %s", i + 1, row, MenuOnOff(on));
		line(72 + i * (MenuDesignLineH() + 10), MenuToggleRgb(on), buf);
	}
	line(72 + kElimLineCount * (MenuDesignLineH() + 10) + 8, cHint,
		UiText(UiId::Text_ed168d08, L"    完整/精简预设仍在上一页 [5]"));
	footer();
}

template <class Line, class Rule, class Footer>
void SpeedHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageSpeed) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_665ff202, L"速度表  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_cbbcf735, L"本机水平速度，不是垂直速度"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kSpeedMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kSpeedMenuItems[i].action) {
		case InstrumentHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_724762d7, L"[1] 显示速度表 %s"), MenuOnOff(g_optSpeed));
			rowColor = MenuToggleRgb(g_optSpeed);
			break;
		case InstrumentHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
				g_speedScale, g_speedFont);
			rowColor = cAdjust;
			break;
		case InstrumentHudMenuAction::ToggleTexture:
			swprintf_s(buf, _countof(buf), UiText(UiId::MateAlertStyle, L"[2] 显示样式 【%s】"),
				g_speedTexture ? UiText(UiId::MateAlertStyleTexture, L"贴图")
					: UiText(UiId::MateAlertStyleDraw, L"游戏内绘制"));
			break;
		case InstrumentHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kSpeedMenuItems[i].action == InstrumentHudMenuAction::Toggle) {
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
		}
	}
	footer();
}

template <class Line, class Rule, class Footer>
void RoundTimerHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageRoundTimer) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_fab7d471, L"局内计时器  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_e17f576e, L"从回合开始计时，不是本机时钟"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kRoundTimerMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kRoundTimerMenuItems[i].action) {
		case InstrumentHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_4901d872, L"[1] 显示计时器 %s"), MenuOnOff(g_optTimer));
			rowColor = MenuToggleRgb(g_optTimer);
			break;
		case InstrumentHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
				g_timerScale, g_timerFont);
			rowColor = cAdjust;
			break;
		case InstrumentHudMenuAction::ToggleTexture:
			swprintf_s(buf, _countof(buf), UiText(UiId::MateAlertStyle, L"[2] 显示样式 【%s】"),
				g_timerTexture ? UiText(UiId::MateAlertStyleTexture, L"贴图")
					: UiText(UiId::MateAlertStyleDraw, L"游戏内绘制"));
			break;
		case InstrumentHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kRoundTimerMenuItems[i].action == InstrumentHudMenuAction::Toggle) {
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
		}
	}
	footer();
}
