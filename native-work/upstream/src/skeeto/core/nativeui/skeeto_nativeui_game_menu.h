#pragma once
#include "nativeui/skeeto_nativeui_menu.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif

struct GameUiMenuItem { UiId label; const wchar_t* chinese; int page; };
static constexpr GameUiMenuItem kGameUiMenuItems[] = {
	{UiId::GameUiMainEntry, L"[1] 自定义主菜单UI 【进入设置】", kMenuPageMainMenuUi},
	{UiId::GameUiEscEntry, L"[2] 自定义ESC菜单UI 【进入设置】", kMenuPageEscMenuUi},
	{UiId::GameUiChatEntry, L"[3] 自定义聊天框 【进入设置】", kMenuPageChatUi},
	{UiId::GameUiConsoleEntry, L"[4] 自定义控制台面板 【进入设置】", kMenuPageConsoleUi},
};
static_assert(_countof(kGameUiMenuItems) <= kMenuItemsPerPage, "game UI hub exceeds one page");

inline bool GameUiHubMenuKey(int digit) {
	if (g_menuPage != kMenuPageGameUi) return false;
	if (digit == 0) {
		g_menuPage = 0;
		g_menuSub = 0;
		MenuMarkDirty();
		return true;
	}
	if (digit >= 1 && digit <= (int)_countof(kGameUiMenuItems)) {
		g_menuPage = kGameUiMenuItems[digit - 1].page;
		g_menuSub = 0;
		MenuMarkDirty();
		return true;
	}
	return false;
}

inline bool NativeUiPagesMenuKey(int digit) {
	if (g_menuPage == kMenuPageChatUiPosition) {
		if (digit == 0) {
			g_menuPage = g_menuPagePrev = kMenuPageChatUi;
			g_menuSub = g_nativeUiMenuSelection[0] / kMenuItemsPerPage;
			MenuMarkDirty();
			return true;
		}
		if (digit == 1) {
			NativeUiMenuResetPosition();
			return true;
		}
		return false;
	}
	const int target = NativeUiMenuTarget(g_menuPage);
	if (target < 0) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageGameUi;
		g_menuSub = 0;
		return true;
	}
	if (digit >= 1 && digit <= kMenuItemsPerPage) {
		NativeUiMenuStep(target, g_menuSub * kMenuItemsPerPage + digit - 1, 1, true);
		return true;
	}
	return false;
}

template <class Line, class Rule, class Footer>
void GameUiHubMenuPaint(Line line, Rule rule, Footer footerNav, COLORREF cTitle, COLORREF cText) {
	if (g_menuPage != kMenuPageGameUi) return;
	line(10, cTitle, UiText(UiId::GameUiTitle, L"自定义游戏UI"));
	rule();
	for (int i = 0; i < (int)_countof(kGameUiMenuItems); ++i) {
		const auto& item = kGameUiMenuItems[i];
		line(52 + i * 30, cText, UiText(item.label, item.chinese));
	}
	footerNav();
}

template <class Line, class Rule, class Footer, class PageNav, class Col>
void NativeUiPagesMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, Col col, COLORREF cAdjust) {
	wchar_t buf[192]{};
	if (g_menuPage == kMenuPageChatUiPosition) {
		const auto c = NativeUiConfig(0);
		line(10, cTitle, UiText(UiId::NativeUiPositionTitle, L"聊天框位置"));
		rule();
		swprintf_s(buf, L"X %d%%   Y %d%%", c.v[sknativeui::X], c.v[sknativeui::Y]);
		line(52, cText, buf);
		line(92, cHint, UiText(UiId::NativeUiPositionHint, L"方向键移动，Shift 大步；移动后启用布局覆盖。蓝框为目标位置。"));
		line(142, cText, UiText(UiId::NativeUiPositionReset, L"[1] 复位聊天框位置"));
		int screenW = 0, screenH = 0;
		if (SurfGetScreenSize(&screenW, &screenH)) {
			const auto r = sknativeui::Bounds(c, screenW, screenH);
			SurfColor(153, 204, 255, 220);
			SurfOutline(r.x, r.y, r.x + r.w, r.y + r.h);
		}
		footerNav();
		return;
	}
	const int target = NativeUiMenuTarget(g_menuPage);
	if (target < 0) return;
	const auto c = NativeUiConfig(target);
	line(10, cTitle, target ? UiText(UiId::NativeUiConsoleTitle, L"自定义控制台面板")
		: UiText(UiId::NativeUiChatTitle, L"自定义聊天框"));
	rule();
	const int count = NativeUiMenuCount(target);
	for (int row = 0; row < kMenuItemsPerPage; ++row) {
		const int index = g_menuSub * kMenuItemsPerPage + row;
		const auto* item = NativeUiMenuItemAt(target, index);
		if (!item) break;
		wchar_t value[96]{}, text[240]{};
		NativeUiMenuValue(c, item->field, value);
		const bool selected = index == g_nativeUiMenuSelection[target];
		const bool numeric = item->field != sknativeui::Count && !sknativeui::Toggle(item->field)
			&& !sknativeui::Color(item->field) && item->field != sknativeui::FontFace && item->field != sknativeui::X;
		swprintf_s(text, L"[%d] %s%s  %s%s", row + 1, selected ? L"> " : L"",
			UiText(item->label, item->chinese), value, numeric ? L"  - / +" : L"");
		COLORREF color = cText;
		if (item->field != sknativeui::Count && sknativeui::Toggle(item->field))
			color = col(c.v[item->field] != 0);
		else if (item->field != sknativeui::Count && sknativeui::Color(item->field)) {
			const int rgb = c.v[item->field];
			color = RGB(rgb >> 16, (rgb >> 8) & 255, rgb & 255);
		} else if (numeric) {
			color = cAdjust;
		}
		line(52 + row * 30, color, text);
	}
	line(338, cHint, UiText(UiId::NativeUiMenuHint, L"数字键选中数值项，-/+ 微调；开关直接切换，颜色和字体点击切换。"));
	line(371, cHint, target ? UiText(UiId::NativeUiConsoleRgbHint, L"精确 RGB：skeeto_console_ui color text 153 204 255（详见教程）")
		: UiText(UiId::NativeUiChatRgbHint, L"精确 RGB：skeeto_chat_ui color text 153 204 255（详见教程）"));
	line(404, cHint, NativeUiStatusText(target));
	pageNav(MenuPageCountForItems(count));
	footerNav();
}