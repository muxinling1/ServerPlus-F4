#pragma once
#include "hud/satellite/skeeto_hud.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

#ifndef SKEETO_POS_SCALE_HUD_MENU_ITEM_DEFINED
#define SKEETO_POS_SCALE_HUD_MENU_ITEM_DEFINED
enum class PosScaleHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct PosScaleHudMenuItem { PosScaleHudMenuAction action; };
#endif

inline constexpr PosScaleHudMenuItem kMapProgressHudMenuItems[] = {
	{PosScaleHudMenuAction::Toggle}, {PosScaleHudMenuAction::AdjustScale}, {PosScaleHudMenuAction::ResetPosition},
};
static_assert(_countof(kMapProgressHudMenuItems) == 3 && _countof(kMapProgressHudMenuItems) <= kMenuItemsPerPage,
	"map progress HUD settings must stay within one numbered page");

int MapProgressHudMenuPageCount();

template <class Line, class Rule, class Footer>
void MapProgressHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageMapProgressHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_720e5a20, L"关卡名 / 章节进度  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_902b3db1, L"只读当前地图名，不扫实体、不读任务文件"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kMapProgressHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kMapProgressHudMenuItems[i].action) {
		case PosScaleHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_1aa7c28f, L"[1] 显示关卡名 HUD %s"), MenuOnOff(g_optMapHud));
			rowColor = MenuToggleRgb(g_optMapHud);
			break;
		case PosScaleHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
				g_mapHudScale, g_mapHudFont);
			rowColor = cAdjust;
			break;
		case PosScaleHudMenuAction::ResetPosition:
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
		if (kMapProgressHudMenuItems[i].action == PosScaleHudMenuAction::Toggle) {
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_e0b0fd6f, L"    官图：战役中文名 + 第几/共几关 + 地图代码"), MenuHintGap());
			y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_caf17fe4, L"    上方战役名，下方章节名；名称缺失时回退原显示"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
		}
	}
	footer();
}

bool MapProgressHudMenuKey(int digit);
bool MapProgressHudMenuAdjust(int dir);