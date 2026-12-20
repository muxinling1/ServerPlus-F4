#pragma once
#include "hud/satellite/skeeto_netgraph_hud_externs.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

enum class NetGraphHudMenuAction : unsigned char { Toggle, CycleDetail, AdjustScale, ResetPosition, ToggleTexture };
struct NetGraphHudMenuItem {
	UiId labelId;
	const wchar_t* label;
	UiId hintId;
	const wchar_t* hint;
	NetGraphHudMenuAction action;
};

inline constexpr NetGraphHudMenuItem kNetGraphHudMenuItems[] = {
	{UiId::Text_8fe6b4be, L"[1] 显示网络参数 HUD %s", UiId::Text_333620ea,
		L"    开启时隐藏原版 net_graph；关闭后恢复开启前的档位", NetGraphHudMenuAction::Toggle},
	{UiId::NetGraphHudDetailToggle, L"[2] 信息显示 【%s】", UiId::NetGraphHudDetailHint,
		L"    简洁：FPS / Ping / Lerp、SV Tick / CL Tick、Loss / Choke。完整：再加 IN/OUT 流量；SV 为服务器帧率，VAR 为帧时间抖动（msec）。", NetGraphHudMenuAction::CycleDetail},
	{UiId::Text_21a3e2e2, L"[3] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift+`-`/`=`", UiId::Text_5e126387,
		L"    方向键全屏挪位置（按住连移，Shift 大步）", NetGraphHudMenuAction::AdjustScale},
	{UiId::Text_7fee52ab, L"[4] 复位位置（左上）", UiId::Text_1f1a80bd,
		L"    SERVER / CLIENT 对应原版 net_graph 的实际收包与发包频率", NetGraphHudMenuAction::ResetPosition},
	{UiId::MateAlertStyle, L"[2] 显示样式 【%s】", UiId::NetGraphHudTextureHint,
		L"    未安装新素材包时使用游戏内绘制", NetGraphHudMenuAction::ToggleTexture},
};
static_assert(_countof(kNetGraphHudMenuItems) <= kMenuItemsPerPage);

inline const wchar_t* NetGraphHudDetailLabel() {
	return g_netGraphHudDetail
		? UiText(UiId::NetGraphHudDetailFull, L"完整")
		: UiText(UiId::NetGraphHudDetailCompact, L"简洁");
}

template <class Line, class Rule, class Footer>
void NetGraphHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageNetGraphHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_9085cf99, L"网络参数 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::NetGraphHudHint,
		L"显示 FPS、Ping、Loss、Choke、Lerp、SV Tick / CL Tick；完整模式另含 IN/OUT、SV（服务器帧率）、VAR（抖动 msec）。"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kNetGraphHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		const auto& item = kNetGraphHudMenuItems[i];
		const wchar_t* label = UiText(item.labelId, item.label);
		switch (item.action) {
		case NetGraphHudMenuAction::Toggle:
			swprintf_s(buf, 192, label, MenuOnOff(g_optNetGraphHud));
			rowColor = MenuToggleRgb(g_optNetGraphHud);
			break;
		case NetGraphHudMenuAction::ToggleTexture:
			swprintf_s(buf, 192, UiText(UiId::MateAlertStyle, L"[2] 显示样式 【%s】"),
				g_netGraphHudTexture ? UiText(UiId::MateAlertStyleTexture, L"贴图")
					: UiText(UiId::MateAlertStyleDraw, L"游戏内绘制"));
			rowColor = cAdjust;
			break;
		case NetGraphHudMenuAction::CycleDetail:
			swprintf_s(buf, 192, label, NetGraphHudDetailLabel());
			break;
		case NetGraphHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, label,
				g_netGraphHudScale, g_netGraphHudFont);
			rowColor = cAdjust;
			break;
		case NetGraphHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), label, _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + (digit == 1 ? 4 : 8);
		const wchar_t* hint = UiText(item.hintId, item.hint);
		if (item.action == NetGraphHudMenuAction::AdjustScale) {
			line(y, RGB(180, 220, 255), hint);
			y += lh + 10;
		} else {
			const int inset = item.action == NetGraphHudMenuAction::ResetPosition ? 0 : 4;
			y = SurfWrapDesign(y - inset, cMuted, hint, MenuHintGap());
		}
	}
	footer();
}