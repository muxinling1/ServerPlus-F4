#pragma once
#include "clientux/combat/skeeto_throw_notice.h"
#include "clientux/combat/skeeto_throw_notice_externs.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

enum class ThrowNoticeHudMenuAction : unsigned char { Toggle };
struct ThrowNoticeHudMenuItem { ThrowNoticeHudMenuAction action; };
inline constexpr ThrowNoticeHudMenuItem kThrowNoticeHudMenuItems[] = { {ThrowNoticeHudMenuAction::Toggle} };
static_assert(_countof(kThrowNoticeHudMenuItems) == 1 && _countof(kThrowNoticeHudMenuItems) <= kMenuItemsPerPage,
	"throw notice HUD settings must stay within one numbered page");

int ThrowNoticeHudMenuPageCount();
bool ThrowNoticeHudMenuKey(int digit);

template <class Line, class Rule, class Footer>
void ThrowNoticeHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageThrowNoticeHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_12441b4f, L"队友投掷物提示 HUD  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf); rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_46438e18, L"仅在队友真正投掷燃烧瓶、胆汁瓶或土质炸弹后显示玩家名字和投掷物类型，持续约 5 秒。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kThrowNoticeHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kThrowNoticeHudMenuItems[i].action) {
			case ThrowNoticeHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_ca41d479, L"[1] 显示队友投掷物提示 HUD %s"), MenuOnOff(g_optThrowNoticeHud));
				rowColor = MenuToggleRgb(g_optThrowNoticeHud);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
		}
		y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_a3a9da41, L"    依据实际投射物的投掷者网络数据；传递道具不触发。"), MenuHintGap());
		footer();
	
}

