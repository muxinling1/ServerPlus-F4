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

#include "ui_main/skeeto_mainui_editor_host.h"
#include "ui_main/skeeto_mainui_shortcuts.h"
#include <atomic>

void MainUiSetEnabled(bool enabled);
void MainUiUseNative();
extern std::atomic_bool g_mainUiMenuContext;
extern std::atomic_int g_mainUiRequest;
extern bool g_mainUiHotkeySeed;
extern int g_mainUiAccent;
extern bool g_optMainMenuUi;
enum class MainUiSetupAction : unsigned char {
	ToggleEnabled,
	CycleAccent,
	ShowHome,
	UseNative,
	ToggleFixedShortcuts,
};
struct MainUiSetupItem {
	UiId labelId;
	const wchar_t* fallback;
	MainUiSetupAction action;
};
static constexpr MainUiSetupItem kMainUiSetupItems[] = {
	{UiId::MainUiEnabled, L"[1] 自定义主菜单 %s", MainUiSetupAction::ToggleEnabled},
	{UiId::MainUiAccentSetup, L"[2] 强调色 [%d / 6]", MainUiSetupAction::CycleAccent},
	{UiId::MainUiShowHome, L"[3] 返回自定义主菜单（仅游戏主菜单）", MainUiSetupAction::ShowHome},
	{UiId::MainUiNativeSession, L"[4] 本次暂用原版主菜单", MainUiSetupAction::UseNative},
	{UiId::MainUiFixedSetup, L"[5] 固定 F3/F4/F5 快捷键 %s", MainUiSetupAction::ToggleFixedShortcuts},
};
static constexpr int MainUiSetupItemCount() {
	return static_cast<int>(sizeof(kMainUiSetupItems) / sizeof(kMainUiSetupItems[0]));
}
static constexpr bool MainUiSetupItemsUnique() {
	for (int i = 0; i < MainUiSetupItemCount(); ++i)
		for (int j = i + 1; j < MainUiSetupItemCount(); ++j)
			if (kMainUiSetupItems[i].action == kMainUiSetupItems[j].action) return false;
	return true;
}
static_assert(MainUiSetupItemCount() <= kMenuItemsPerPage, "main menu setup page exceeds the numbered row limit");
static_assert(MainUiSetupItemsUnique(), "duplicate main menu setup action");

bool MainUiSetupMenuKey(int digit);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void MainUiSetupMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageMainMenuUi) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::MainUiSetupTitle, L"自定义主菜单 UI  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
for (int i = 0; i < MainUiSetupItemCount(); ++i) {
	const MainUiSetupItem& item = kMainUiSetupItems[i];
	wchar_t text[192]{};
	COLORREF color = cText;
	switch (item.action) {
	case MainUiSetupAction::ToggleEnabled:
		swprintf_s(text, _countof(text), UiText(item.labelId, item.fallback), onoff(g_optMainMenuUi));
		color = col(g_optMainMenuUi);
		break;
	case MainUiSetupAction::CycleAccent:
		swprintf_s(text, _countof(text), UiText(item.labelId, item.fallback), g_mainUiAccent + 1);
		break;
	case MainUiSetupAction::ShowHome:
	case MainUiSetupAction::UseNative:
		wcsncpy_s(text, _countof(text), UiText(item.labelId, item.fallback), _TRUNCATE);
		break;
	case MainUiSetupAction::ToggleFixedShortcuts:
		swprintf_s(text, _countof(text), UiText(item.labelId, item.fallback), onoff(g_mainUiShortcuts.fixed));
		color = col(g_mainUiShortcuts.fixed);
		break;
	default:
		text[0] = L'\0';
		break;
	}
	MenuRenumberItem(text, _countof(text), i + 1);
	line(52 + i * 30, color, text);
}
line(242, cHint, UiText(UiId::MainUiSetupHint, L"鼠标点击、方向键 / Tab 与 Enter；主菜单设置中可绑定或解绑快捷键。快速创建大厅使用原生战役选图。"));
line(282, cHint, UiText(UiId::MainUiOverlayHint, L"原生弹窗与控制台优先。Shift+Tab 暂停自绘，关闭 Steam 界面后用自定义快捷键或 skeeto_mainmenu home 返回。"));
footerNav();

}
