#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "platform/skeeto_plugins.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <cmath>

extern unsigned g_pluginMenuSlot;
extern unsigned g_pluginMenuDepth;
extern int g_pluginMenuSelection;
extern int g_pluginMenuRestoreSub;

void PluginMenuPaintPump(int mode);
bool PluginMenuRefresh();
void PluginMenuStep(int digit);
bool PluginHubMenuAdjust(int direction);
bool PluginHubMenuKey(int digit);

const wchar_t* PluginStateText(skplugins::State state);
const wchar_t* PluginMenuName(const skplugins::Plugin& plugin);
bool PluginMenuSnapshotReady();
int PluginMenuPageCount(int page);
void PluginMenuValue(const skplugins::Item& row, wchar_t (&out)[160]);

template <class Line, class Rule, class Footer, class Pager>
void PluginHubMenuPaint(Line line, Rule rule, Footer footer, Pager pager,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust) {
	if (g_menuPage != kMenuPagePluginPlatform && g_menuPage != kMenuPagePluginPage) return;
	wchar_t text[320]{};
	if (g_menuPage == kMenuPagePluginPlatform) {
		line(10, cTitle, UiText(UiId::PluginPlatformTitle, L"Skeeto插件平台"));
		rule();
		const int count = 1 + (int)skplugins::Count();
		for (int row = 0; row < kMenuItemsPerPage; ++row) {
			const int index = g_menuSub * kMenuItemsPerPage + row;
			if (index >= count) break;
			if (index == 0) {
				swprintf_s(text, UiText(UiId::PluginStartupOption, L"[%d] 启动时加载插件 %s"), row + 1,
					g_optPluginPlatform ? UiText(UiId::Text_10ffed01, L"【开】") : UiText(UiId::Text_d50b7932, L"【关】"));
				line(52 + row * 30, g_optPluginPlatform ? RGB(50, 255, 50) : RGB(255, 50, 50), text);
			} else {
				const auto& plugin = *skplugins::At((unsigned)index - 1);
				swprintf_s(text, L"[%d] %s %s  [%s]", row + 1, PluginMenuName(plugin), plugin.version, PluginStateText(plugin.state));
				line(52 + row * 30, cText, text);
			}
		}
		int hintY = SurfWrapDesign(338, cHint,
			UiText(UiId::PluginRestartHint, L"装载开关下次启动生效；已载入插件需完全退出游戏才会移除。"), MenuHintGap());
		hintY = SurfWrapDesign(hintY, cHint,
			UiText(UiId::PluginLaunchHint, L"启动项 -skeeto_plugin_platform 0/1 只覆盖本次启动，不改保存的开关。"), MenuHintGap());
		line(hintY, cHint,
			skplugins::Loading() ? UiText(UiId::PluginLoading, L"正在装载插件")
			: skplugins::Started() ? UiText(UiId::PluginSessionOn, L"本进程已启动平台；入口 DLL 放在 bin\\skeeto\\plugins\\。")
			: UiText(UiId::PluginSessionOff, L"本进程未启动平台，不会扫描插件目录或执行插件。"));
		hintY += MenuDesignLineH() + 6;
		if (skplugins::ScanError()) {
			swprintf_s(text, UiText(UiId::PluginScanError, L"插件目录读取失败，系统错误码：%u"), skplugins::ScanError());
			line(hintY, cAdjust, text);
		} else if (skplugins::Limited())
			line(hintY, cAdjust, UiText(UiId::PluginLimitHint, L"入口数量超过上限；本次最多处理 32 个 DLL。"));
		else if (!skplugins::Count() && skplugins::Started() && !skplugins::Loading())
			line(hintY, cMuted, UiText(UiId::PluginEmpty, L"未发现插件入口 DLL。"));
		pager(PluginMenuPageCount(g_menuPage));
		footer();
		return;
	}
	const auto* plugin = skplugins::At(g_pluginMenuSlot);
	if (!plugin) {
		line(10, cTitle, UiText(UiId::PluginPlatformTitle, L"Skeeto插件平台"));
		rule();
		footer();
		return;
	}
	const bool ready = PluginMenuSnapshotReady();
	const auto& page = skplugins::CurrentPage();
	line(10, cTitle, ready ? page.title : PluginMenuName(*plugin));
	rule();
	if (ready && !skplugins::Pending())
		for (int row = 0; row < kMenuItemsPerPage; ++row) {
			const int index = g_menuSub * kMenuItemsPerPage + row;
			if (index >= (int)page.count) break;
			const auto& item = page.items[index];
			wchar_t value[160]{};
			PluginMenuValue(item, value);
			swprintf_s(text, L"[%d] %s  %s", row + 1, item.label, value);
			COLORREF color = cText;
			if (item.flags & SKT_MENU_DISABLED || item.type == SKT_MENU_INFO) color = cMuted;
			else if (item.type == SKT_MENU_NUMBER)
				color = MenuAdjustLabel(text, _countof(text), index == g_pluginMenuSelection, cAdjust);
			else if (item.type == SKT_MENU_TOGGLE) color = item.value ? RGB(50, 255, 50) : RGB(255, 50, 50);
			line(52 + row * 30, color, text);
		}
	else
		line(52, cMuted,
			skplugins::Pending() ? UiText(UiId::PluginWorking, L"正在更新插件菜单")
			: plugin->hasMenu ? PluginStateText(plugin->state) : UiText(UiId::PluginNoMenu, L"此插件未提供菜单页。"));
	swprintf_s(text, UiText(UiId::PluginAttribution, L"作者：%s    版本：%s"), plugin->author, plugin->version);
	line(338, cHint, text);
	swprintf_s(text, UiText(UiId::PluginResult, L"状态：%s    返回码：%u"), PluginStateText(plugin->state), plugin->error);
	line(371, cHint, text);
	line(404, cHint, UiText(UiId::PluginKeysHint, L"数字键操作；数值项先选中再 -/+；R 刷新；0 返回。"));
	pager(PluginMenuPageCount(g_menuPage));
	footer();
}
