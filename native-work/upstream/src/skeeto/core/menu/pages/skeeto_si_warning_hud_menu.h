#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

enum class SiWarningMenuAction : unsigned char { ToggleSpawn, ToggleProximity, CycleStyle, AdjustSize, ResetPosition };
struct SiWarningMenuItem { SiWarningMenuAction action; };
inline constexpr SiWarningMenuItem kSiWarningMenuItems[] = {
	{SiWarningMenuAction::ToggleSpawn}, {SiWarningMenuAction::ToggleProximity},
	{SiWarningMenuAction::CycleStyle}, {SiWarningMenuAction::AdjustSize},
	{SiWarningMenuAction::ResetPosition},
};
static_assert(_countof(kSiWarningMenuItems) == 5 && _countof(kSiWarningMenuItems) <= kMenuItemsPerPage,
	"special infected warning menu must stay within one numbered page");

template <class Line, class Rule, class Footer, class OnOff, class Col>
void SiWarningHudMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageSiWarningHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_5d3e771d, L"特感预警 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	line(48, cHint, UiText(UiId::Text_f06d5041, L"必须先开启“大幅降低无声特感发生的概率”；本 HUD 才会工作。可调整整体位置和大小。"));
	for (int i = 0; i < SinglePageMenuItemCount(kSiWarningMenuItems); ++i) {
		const int digit = i + 1;
		const SiWarningMenuAction action = kSiWarningMenuItems[i].action;
		const int y = action == SiWarningMenuAction::ResetPosition ? 242 : 82 + i * 32;
		COLORREF rowColor = cText;
		switch (action) {
		case SiWarningMenuAction::ToggleSpawn:
			swprintf_s(buf, 192, UiText(UiId::Text_488f3fb2, L"[1] 特感出生提示 HUD %s"), onoff(g_optClientSiSpawnHud));
			rowColor = col(g_optClientSiSpawnHud);
			break;
		case SiWarningMenuAction::ToggleProximity:
			swprintf_s(buf, 192, UiText(UiId::Text_70c4b307, L"[2] 特感近身提示 HUD %s"), onoff(g_optClientSiProximityHud));
			rowColor = col(g_optClientSiProximityHud);
			break;
		case SiWarningMenuAction::CycleStyle:
			swprintf_s(buf, 192, UiText(UiId::SiWarningStyleLabel, L"[3] 样式 【%s】"),
				g_siWarnStyle ? UiText(UiId::SiWarningStyleIcon, L"透明图标")
					: UiText(UiId::SiWarningStyleText, L"文字"));
			break;
		case SiWarningMenuAction::AdjustSize:
			swprintf_s(buf, 192, UiText(UiId::Text_4b2413bb, L"[4] 整体大小 【%d%%】  `-`/`=`"), g_siWarnScale);
			rowColor = cAdjust;
			break;
		case SiWarningMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_96a4811a, L"[5] 复位位置（上中）"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
	}
	line(210, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
	footerNav();
}

bool SiWarningHudMenuKey(int digit);
bool SiWarningHudMenuAdjust(int dir);