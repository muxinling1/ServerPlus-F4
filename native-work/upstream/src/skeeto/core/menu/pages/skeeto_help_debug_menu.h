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

enum class HelpDebugMenuAction : unsigned char { ToggleDebugLog, OpenDisclaimer, OpenDeveloperUrl, OpenOpenSourceUrl, OpenSponsorUrl };
struct HelpDebugMenuItem { HelpDebugMenuAction action; };
static constexpr HelpDebugMenuItem kHelpDebugMenuItems[] = {
	{HelpDebugMenuAction::ToggleDebugLog}, {HelpDebugMenuAction::OpenDisclaimer},
	{HelpDebugMenuAction::OpenDeveloperUrl}, {HelpDebugMenuAction::OpenOpenSourceUrl},
	{HelpDebugMenuAction::OpenSponsorUrl},
};
static_assert(_countof(kHelpDebugMenuItems) == 5 && _countof(kHelpDebugMenuItems) <= kMenuItemsPerPage,
	"help/debug settings must stay within one numbered page");



bool HelpDebugMenuKey(int digit);
bool DisclaimerMenuKey(int digit);

template <class Line, class Rule, class Footer>
void DisclaimerMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted) {
	if (g_menuPage != kMenuPageDisclaimer) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::DisclaimerTitle, L"免责说明  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	y = SurfWrapDesign(y, cText, UiText(UiId::DisclaimerBody1,
		L"    Skeeto 会读取、修改游戏进程内存；部分功能使用内存补丁和 Hook。这些技术与注入式外挂有相似之处。服务器或反作弊如何看待它，我无法保证。"), MenuHintGap());
	y = SurfWrapDesign(y + 8, cText, UiText(UiId::DisclaimerBody2,
		L"    我的原则是确保Skeeto只在不禁止mod的服务器内可用（若一个服务器本身不对mod做限制，那我默认它对Skeeto这种东西也是包容的）。我也只开发我认为不过分的功能。这个尺度带有主观性，你可能有不同判断。"), MenuHintGap());
	y = SurfWrapDesign(y + 8, cHint, UiText(UiId::DisclaimerBody3,
		L"    请遵守所在服务器的规则。允许 Mod 不代表接受所有功能；拿不准时，先关闭相关功能。默认开启的按键列表只显示可绑定指令，不会开启实际游戏功能。"), MenuHintGap());
	y = SurfWrapDesign(y + 8, RGB(255, 100, 100), UiText(UiId::DisclaimerBody4,
		L"    Skeeto所有功能默认保持关闭，没有按着你的头强制你去使用任何一个功能。比较危险和敏感的功能菜单提示里都会用醒目的红字告诉你。"), MenuHintGap());
	y = SurfWrapDesign(y + 8, cMuted, UiText(UiId::DisclaimerBody5,
		L"    请酌情使用。违反服务器规则、被反作弊拦截，或游戏更新后出现问题，后果由你自行承担。"), MenuHintGap());
	footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void HelpDebugMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageHelpDebug) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_69680df0, L"帮助与调试  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kHelpDebugMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kHelpDebugMenuItems[i].action) {
	case HelpDebugMenuAction::ToggleDebugLog:
		swprintf_s(buf, 192, UiText(UiId::Text_305b68ab, L"[1] 输出 debug 日志 skeeto.log %s"), onoff(DebugLogWanted()));
		rowColor = g_debugLogLaunch ? cMuted : col(g_optDebugLog);
		break;
	case HelpDebugMenuAction::OpenDisclaimer:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::DisclaimerEntry, L"[2] 免责说明 【进入说明】"), _TRUNCATE);
		break;
	case HelpDebugMenuAction::OpenDeveloperUrl:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::SkeetoDeveloperEntry, L"[3] Skeeto开发者"), _TRUNCATE);
		break;
	case HelpDebugMenuAction::OpenOpenSourceUrl:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::SkeetoOpenSourceEntry, L"[4] skeeto开源仓库"), _TRUNCATE);
		break;
	case HelpDebugMenuAction::OpenSponsorUrl:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::SkeetoSponsorEntry, L"[5] 赞助 Skeeto"), _TRUNCATE);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh;
	if (kHelpDebugMenuItems[i].action == HelpDebugMenuAction::ToggleDebugLog) {
		y = SurfWrapDesign(y, cMuted, g_debugLogLaunch
			? UiText(UiId::DebugLogLaunchHint, L"    -skeeto_debug 已在本次启动强制开启日志；移除启动项并重启后可在此切换。")
			: UiText(UiId::Text_da823711, L"    默认关闭。关闭时不创建、不写入该文件，对游戏无影响"), MenuHintGap());
	}
}
footerNav();

}
