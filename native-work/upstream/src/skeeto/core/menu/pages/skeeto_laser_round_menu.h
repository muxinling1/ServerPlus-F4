#pragma once
#include "hud/satellite/skeeto_hud.h"
#include "clientux/system/skeeto_laser_round.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

enum class LaserRoundNoticeMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct LaserRoundNoticeMenuItem { LaserRoundNoticeMenuAction action; };
inline constexpr LaserRoundNoticeMenuItem kLaserRoundNoticeMenuItems[] = {
	{LaserRoundNoticeMenuAction::Toggle}, {LaserRoundNoticeMenuAction::AdjustScale},
	{LaserRoundNoticeMenuAction::ResetPosition},
};
static_assert(_countof(kLaserRoundNoticeMenuItems) == 3 && _countof(kLaserRoundNoticeMenuItems) <= kMenuItemsPerPage,
	"laser round notice settings must stay within one numbered page");

int LaserRoundNoticeMenuPageCount();
bool LaserRoundNoticeMenuKey(int digit);
bool LaserRoundNoticeMenuAdjust(int dir);

template <class Line, class Rule, class Footer>
void LaserRoundNoticeMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageLaserRoundNotice) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::LaserRoundNoticeTitle, L"红点局提示  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf); rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::LaserRoundNoticePageHint,
			L"本章节首次确认可拾取激光瞄准器时提示 10 秒；允许延后，仅看客户端已同步的实体。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kLaserRoundNoticeMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kLaserRoundNoticeMenuItems[i].action) {
			case LaserRoundNoticeMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::LaserRoundNoticeEnabled, L"[1] 显示红点局提示 %s"), MenuOnOff(LaserRoundNoticeEnabled()));
				rowColor = MenuToggleRgb(LaserRoundNoticeEnabled());
				break;
			case LaserRoundNoticeMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::LaserRoundNoticeSize, L"[2] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					LaserRoundMenuState().scale, LaserRoundMenuState().font);
				rowColor = cAdjust;
				break;
			case LaserRoundNoticeMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::LaserRoundNoticeReset, L"[3] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kLaserRoundNoticeMenuItems[i].action == LaserRoundNoticeMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::LaserRoundNoticePosHint,
					L"方向键挪位置，Shift 大步移动。"));
				y += lh + 4;
			}
		}
		footer();
	
}

