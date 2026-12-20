#pragma once
#include "hud/satellite/skeeto_clock_hud_externs.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

enum class ClockHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition, ToggleTexture };
struct ClockHudMenuItem { ClockHudMenuAction action; };
inline constexpr ClockHudMenuItem kClockHudMenuItems[] = {
	{ClockHudMenuAction::Toggle}, {ClockHudMenuAction::AdjustScale}, {ClockHudMenuAction::ResetPosition},
	{ClockHudMenuAction::ToggleTexture},
};

template <class Line, class Rule, class Footer>
void ClockHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageWorldClock) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_6d47e392, L"世界时间  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_adffff69, L"本机本地时间，不是游戏内时间"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kClockHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kClockHudMenuItems[i].action) {
		case ClockHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_38900053, L"[1] 显示世界时间 %s"), MenuOnOff(g_optClock));
			rowColor = MenuToggleRgb(g_optClock);
			break;
		case ClockHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift+Ctrl+`-`/`=`"),
				g_clockScale, g_clockFont);
			rowColor = cAdjust;
			break;
		case ClockHudMenuAction::ToggleTexture:
			swprintf_s(buf, _countof(buf), UiText(UiId::MateAlertStyle, L"[2] 显示样式 【%s】"),
				g_clockTexture ? UiText(UiId::MateAlertStyleTexture, L"贴图")
					: UiText(UiId::MateAlertStyleDraw, L"游戏内绘制"));
			break;
		case ClockHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cHint;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kClockHudMenuItems[i].action == ClockHudMenuAction::Toggle) {
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
		}
	}
	footer();
}