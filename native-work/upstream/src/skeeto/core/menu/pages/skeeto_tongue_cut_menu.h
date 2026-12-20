#pragma once
#include "clientux/system/skeeto_tongue_cut.h"
#include "clientux/system/skeeto_tongue_cut_externs.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

enum class TongueCutHudMenuAction : unsigned char {
	Toggle, ToggleReady, ToggleResult, ToggleNetComp, SelectAdjOffset, SelectAdjFlash, CycleStyle, SelectAdjScale,
	ResetPosition,
};
struct TongueCutHudMenuItem { TongueCutHudMenuAction action; };
inline constexpr TongueCutHudMenuItem kTongueCutHudMenuItems[] = {
	{TongueCutHudMenuAction::Toggle}, {TongueCutHudMenuAction::ToggleReady}, {TongueCutHudMenuAction::ToggleResult},
	{TongueCutHudMenuAction::ToggleNetComp}, {TongueCutHudMenuAction::SelectAdjOffset},
	{TongueCutHudMenuAction::SelectAdjFlash}, {TongueCutHudMenuAction::CycleStyle},
	{TongueCutHudMenuAction::SelectAdjScale}, {TongueCutHudMenuAction::ResetPosition},
};
static_assert(_countof(kTongueCutHudMenuItems) == 9 && _countof(kTongueCutHudMenuItems) <= kMenuItemsPerPage,
	"tongue cut HUD settings must stay within one numbered page");

int TongueCutHudMenuPageCount();
bool TongueCutHudMenuKey(int digit);
bool TongueCutHudMenuAdjust(int dir);

template <class Line, class Rule, class Footer>
void TongueCutHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageTongueCutHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::TongueCutSetupTitle, L"砍舌提示 HUD 设置  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::TongueCutSetupHint, L"打开本页时循环预览「准备 → 砍！/躲！ → 结果」。文字随手持武器自动切换。"), MenuHintGap());
		y += 4;
		for (int i = 0; i < SinglePageMenuItemCount(kTongueCutHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kTongueCutHudMenuItems[i].action) {
			case TongueCutHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::TongueCutToggle, L"[1] 砍舌提示 HUD %s"), MenuOnOff(g_optClientTongueCutHud));
				rowColor = MenuToggleRgb(g_optClientTongueCutHud);
				break;
			case TongueCutHudMenuAction::ToggleReady:
				swprintf_s(buf, 192, UiText(UiId::TongueCutReadyRow, L"[2] 准备提示与倒计时条 %s"), MenuOnOff(g_tongueCutReady));
				rowColor = MenuToggleRgb(g_tongueCutReady);
				break;
			case TongueCutHudMenuAction::ToggleResult:
				swprintf_s(buf, 192, UiText(UiId::TongueCutResultRow, L"[3] 结果反馈（砍断 / 被拉 / 躲开了） %s"), MenuOnOff(g_tongueCutResult));
				rowColor = MenuToggleRgb(g_tongueCutResult);
				break;
			case TongueCutHudMenuAction::ToggleNetComp:
				swprintf_s(buf, 192, UiText(UiId::TongueCutNetCompRow, L"[4] 自动延迟补偿 %s"), MenuOnOff(g_tongueCutNetComp));
				rowColor = MenuToggleRgb(g_tongueCutNetComp);
				break;
			case TongueCutHudMenuAction::SelectAdjOffset:
				swprintf_s(buf, 192, UiText(UiId::TongueCutOffsetRow, L"[5] %s手动偏移 【%+d ms】"),
					L"", g_tongueCutOffsetMs);
				rowColor = MenuAdjustLabel(buf, _countof(buf), g_tongueCutAdjSel == 0, cAdjust);
				break;
			case TongueCutHudMenuAction::SelectAdjFlash:
				swprintf_s(buf, 192, UiText(UiId::TongueCutFlashRow, L"[6] %s「砍！」/「躲！」显示时长 【%d ms】"),
					L"", g_tongueCutFlashMs);
				rowColor = MenuAdjustLabel(buf, _countof(buf), g_tongueCutAdjSel == 1, cAdjust);
				break;
			case TongueCutHudMenuAction::CycleStyle:
				swprintf_s(buf, 192, UiText(UiId::TongueCutStyleRow, L"[7] 样式 【%s】"),
					g_tongueCutStyle ? UiText(UiId::SiWarningStyleIcon, L"透明图标") : UiText(UiId::SiWarningStyleText, L"文字"));
				break;
			case TongueCutHudMenuAction::SelectAdjScale:
				swprintf_s(buf, 192, UiText(UiId::TongueCutScaleRow, L"[8] %s整体大小 【%d%%】"),
					L"", g_tongueCutScale);
				rowColor = MenuAdjustLabel(buf, _countof(buf), g_tongueCutAdjSel == 2, cAdjust);
				break;
			case TongueCutHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::TongueCutResetRow, L"[9] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh;
			switch (kTongueCutHudMenuItems[i].action) {
			case TongueCutHudMenuAction::Toggle:
				y = SurfWrapDesign(y, cHint, UiText(UiId::TongueCutToggleHint,
					L"    舌头锁定自己就提示，不看武器：小刀/砍刀/消防斧/武士刀/撬棍显示「砍！」，其它武器显示「舌头锁定 / 躲！」。"), MenuHintGap());
				break;
			case TongueCutHudMenuAction::ToggleReady:
				y = SurfWrapDesign(y, cHint, UiText(UiId::TongueCutReadyHint,
					L"    被锁定时显示琥珀色标识和倒计时条，条走空就是挥刀 / 躲避时刻；关闭则只闪提示字。"), MenuHintGap());
				break;
			case TongueCutHudMenuAction::ToggleNetComp:
				y = SurfWrapDesign(y, cHint, UiText(UiId::TongueCutNetCompHint,
					L"    提示提前「插值 lerp + 延迟 ping」，每次计时开始取一次。自开房 ping 接近 0；补偿公式待实测校准。"), MenuHintGap());
				break;
			case TongueCutHudMenuAction::SelectAdjOffset:
				y = SurfWrapDesign(y, cHint, UiText(UiId::TongueCutOffsetHint,
					L"    正数提前、负数推后。按 5 / 6 / 8 选中项目，再用 - / + 调节。"), MenuHintGap());
				break;
			case TongueCutHudMenuAction::SelectAdjScale:
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh;
				break;
			default:
				break;
			}
		}
		footer();
	
}

