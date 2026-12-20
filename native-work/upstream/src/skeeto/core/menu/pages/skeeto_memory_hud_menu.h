#pragma once
#include "hud/satellite/skeeto_memory_hud.h"
#include "settings/skeeto_memory_si_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

enum class MemoryHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition, CycleStyle, CycleInfo, ToggleTexture };
struct MemoryHudMenuItem { MemoryHudMenuAction action; };
inline constexpr MemoryHudMenuItem kMemoryHudMenuItems[] = {
	{MemoryHudMenuAction::Toggle}, {MemoryHudMenuAction::AdjustScale}, {MemoryHudMenuAction::ResetPosition},
	{MemoryHudMenuAction::CycleStyle}, {MemoryHudMenuAction::CycleInfo}, {MemoryHudMenuAction::ToggleTexture},
};

template <class Line, class Rule, class Footer>
void MemoryHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageMemoryHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_d31d1047, L"内存显示 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_9c4a19c1, L"每秒读取游戏缓存、Windows 可用虚拟内存和客户端实体数"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kMemoryHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kMemoryHudMenuItems[i].action) {
		case MemoryHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_25df8613, L"[1] 内存显示 HUD %s"), MenuOnOff(g_optMemoryHud));
			rowColor = MenuToggleRgb(g_optMemoryHud);
			break;
		case MemoryHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_21a3e2e2, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift+`-`/`=`"),
				g_memoryHudScale, g_memoryHudFont);
			rowColor = cAdjust;
			break;
		case MemoryHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_7fee52ab, L"[3] 复位位置（左上）"), _TRUNCATE);
			break;
		case MemoryHudMenuAction::ToggleTexture:
			swprintf_s(buf, 192, UiText(UiId::MateAlertStyle, L"[2] 显示样式 【%s】"),
				g_memoryHudTexture ? UiText(UiId::MateAlertStyleTexture, L"贴图")
					: UiText(UiId::MateAlertStyleDraw, L"游戏内绘制"));
			rowColor = cAdjust;
			break;
		case MemoryHudMenuAction::CycleStyle:
			swprintf_s(buf, 192, UiText(UiId::Text_9cc21175, L"[4] 样式 【%s】"),
				g_memoryHudStyle ? UiText(UiId::Text_f7b079c5, L"简洁") : UiText(UiId::Text_3e616b8c, L"完整"));
			break;
		case MemoryHudMenuAction::CycleInfo:
			swprintf_s(buf, 192, UiText(UiId::MemoryInfoMode, L"[5] 信息 【%s】"),
				g_memoryHudInfo ? UiText(UiId::Text_3e616b8c, L"完整") : UiText(UiId::Text_f7b079c5, L"简洁"));
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + (digit <= 2 ? 6 : 10);
		switch (kMemoryHudMenuItems[i].action) {
		case MemoryHudMenuAction::Toggle:
			y = SurfWrapDesign(y - 6, cMuted, UiText(UiId::Text_ea5d7dd8, L"    直接读取游戏与 Windows 数据，沿用当前字号、位置和样式"), MenuHintGap());
			break;
		case MemoryHudMenuAction::AdjustScale:
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 8;
			break;
		default:
			break;
		}
	}
	int bridge = MemoryHudBridgeState();
	int statusY = y + 8;
	if (!g_engine || !EngInGame())
		statusY = SurfWrapDesign(statusY, RGB(248, 194, 88), UiText(UiId::Text_a6da95fb, L"    状态：进入地图后读取游戏缓存和实体；菜单预览使用示例数据"), MenuHintGap());
	else if (bridge == 2)
		statusY = SurfWrapDesign(statusY, RGB(255, 86, 72), UiText(UiId::Text_01433a34, L"    状态：游戏缓存接口不可用；AV 和实体数据仍可独立显示"), MenuHintGap());
	else if (bridge == 1)
		statusY = SurfWrapDesign(statusY, RGB(80, 230, 145), UiText(UiId::Text_96d1fdb9, L"    状态：游戏缓存接口已就绪"), MenuHintGap());
	else
		statusY = SurfWrapDesign(statusY, cMuted, UiText(UiId::Text_3e5b1316, L"    状态：开启 HUD 或自动清理后读取游戏接口"), MenuHintGap());
	statusY = SurfWrapDesign(statusY, cMuted, UiText(UiId::Text_897126ba, L"    DC=缓存用量/上限  AV=剩余虚拟地址空间  ENTS=当前客户端实体数"), MenuHintGap());
	int memoryHintY = SurfWrapDesign(statusY, RGB(248, 194, 88), UiText(UiId::MemoryCacheExplain,
		L"    锁定：受保护、不可回收的游戏缓存；未锁定：可回收缓存，清理只处理这部分。"), MenuHintGap());
	memoryHintY = SurfWrapDesign(memoryHintY, RGB(248, 194, 88), UiText(UiId::MemoryProcessExplain,
		L"    实际占用：进程当前驻留的物理内存；私有提交：进程独占的已提交内存，可位于物理内存或分页文件。"), MenuHintGap());
	SurfWrapDesign(memoryHintY, RGB(248, 194, 88), UiText(UiId::MemoryLargestExplain,
		L"    最大连续内存：最大的连续空闲虚拟地址块；过小可能使大块内存分配失败，不等于剩余总量。"), MenuHintGap());
	footer();
}