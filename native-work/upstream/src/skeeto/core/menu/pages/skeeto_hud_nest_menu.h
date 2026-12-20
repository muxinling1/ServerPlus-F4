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

inline constexpr PosScaleHudMenuItem kItemHudMenuItems[] = {
	{PosScaleHudMenuAction::Toggle}, {PosScaleHudMenuAction::AdjustScale}, {PosScaleHudMenuAction::ResetPosition},
};
static_assert(_countof(kItemHudMenuItems) == 3 && _countof(kItemHudMenuItems) <= kMenuItemsPerPage,
	"item HUD settings must stay within one numbered page");

int ItemHudMenuPageCount();

template <class Line, class Rule, class Footer>
void ItemHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageItemHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_9df75a0a, L"额外的药包投掷物 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_f4b82c72, L"竖排显示自己的3/4/5号槽位，方便摆到准星附近观察"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kItemHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kItemHudMenuItems[i].action) {
		case PosScaleHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_e3f21fd6, L"[1] 显示道具 HUD %s"), MenuOnOff(g_optItemHud));
			rowColor = MenuToggleRgb(g_optItemHud);
			break;
		case PosScaleHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_de54c72e, L"[2] 整体大小 【%d%%】  `-`/`=`"), g_itemHudScale);
			rowColor = cAdjust;
			break;
		case PosScaleHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_6b2896d5, L"[3] 复位位置（准星右侧）"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kItemHudMenuItems[i].action == PosScaleHudMenuAction::Toggle) {
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_0fdbe35f, L"    从上到下：投掷物、医疗包/电击器、止痛药/肾上腺素"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
		}
	}
	footer();
}

bool ItemHudMenuKey(int digit);
bool ItemHudMenuAdjust(int dir);