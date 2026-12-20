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

enum class TeamHealthMenuAction : unsigned char {
	Toggle, CycleMoveTarget, CycleStyle, AdjustScale, AdjustFont, ResetAllPositions, CycleShow, CycleMaxOthers,
};
struct TeamHealthMenuItem { TeamHealthMenuAction action; };
inline constexpr TeamHealthMenuItem kTeamHealthMenuItems[] = {
	{TeamHealthMenuAction::Toggle}, {TeamHealthMenuAction::CycleMoveTarget}, {TeamHealthMenuAction::CycleStyle},
	{TeamHealthMenuAction::AdjustScale}, {TeamHealthMenuAction::AdjustFont}, {TeamHealthMenuAction::ResetAllPositions},
	{TeamHealthMenuAction::CycleShow}, {TeamHealthMenuAction::CycleMaxOthers},
};
static_assert(_countof(kTeamHealthMenuItems) == 8 && _countof(kTeamHealthMenuItems) <= kMenuItemsPerPage,
	"team health HUD settings must stay within one numbered page");

int TeamHealthMenuPageCount();
bool TeamHudMenuKey(int digit);
bool TeamHudMenuAdjust(int dir);

template <class Line, class Rule, class Footer>
void TeamHealthMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageTeamHealth) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_3bd8812d, L"队友血条  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::Text_79610678, L"生还者血量、倒地、被控等；栏位按玩家槽（自己+最多8名队友），不跟角色模型走"), MenuHintGap());
		y += 4;
		const int lh = MenuDesignLineH();
		for (int i = 0; i < SinglePageMenuItemCount(kTeamHealthMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kTeamHealthMenuItems[i].action) {
			case TeamHealthMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_4792beed, L"[1] 显示队友血条 %s"), MenuOnOff(g_optTeamHud));
				rowColor = MenuToggleRgb(g_optTeamHud);
				break;
			case TeamHealthMenuAction::CycleMoveTarget:
				if (g_teamHudSel == kTeamHudSelSelf) {
					swprintf_s(buf, 192, UiText(UiId::Text_668d8680, L"[2] 正在移动 【自己】"));
					rowColor = RGB(255, 220, 96);
				} else if (g_teamHudSel < kTeamHudSelSelf) {
					swprintf_s(buf, 192, UiText(UiId::Text_8b29df43, L"[2] 正在移动 【%s】"), TeamHudPlayerSlotLabel(g_teamHudSel));
					rowColor = RGB(180, 220, 255);
				} else {
					buf[0] = L'\0';
					rowColor = cMuted;
				}
				break;
			case TeamHealthMenuAction::CycleStyle:
				swprintf_s(buf, 192, UiText(UiId::Text_d6fc9a3e, L"[3] 样式 【%s】"), TeamHudStyleName(g_teamHudStyle));
				rowColor = RGB(180, 220, 255);
				break;
			case TeamHealthMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_179430d2, L"[4] 整体大小 【%d%%】"), g_teamHudScale);
				rowColor = cAdjust;
				break;
			case TeamHealthMenuAction::AdjustFont:
				swprintf_s(buf, 192, UiText(UiId::Text_48cbefdc, L"[5] 字号 【%d】"), g_teamHudFont);
				rowColor = cAdjust;
				break;
			case TeamHealthMenuAction::ResetAllPositions:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_7c8afdbd, L"[6] 复位全部位置"), _TRUNCATE);
				break;
			case TeamHealthMenuAction::CycleShow:
				swprintf_s(buf, 192, UiText(UiId::Text_a199ccdd, L"[7] 显示 【%s】"),
					g_teamHudShow == kTeamHudShowSelf ? UiText(UiId::Text_7fccbe58, L"仅自己") : UiText(UiId::Text_418069d1, L"全队"));
				rowColor = RGB(180, 220, 255);
				break;
			case TeamHealthMenuAction::CycleMaxOthers:
				if (g_teamHudShow == kTeamHudShowSelf)
					swprintf_s(buf, 192, UiText(UiId::Text_f306313f, L"[8] 队友血条最多 【--】"));
				else
					swprintf_s(buf, 192, UiText(UiId::Text_4ab6896a, L"[8] 队友血条最多 【%d】"), g_teamHudMaxOthers);
				rowColor = g_teamHudShow == kTeamHudShowSelf ? cMuted : RGB(180, 220, 255);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			const auto action = kTeamHealthMenuItems[i].action;
			if (action == TeamHealthMenuAction::CycleStyle || action == TeamHealthMenuAction::AdjustScale
				|| action == TeamHealthMenuAction::AdjustFont
				|| (g_teamHudShow != kTeamHudShowSelf && (action == TeamHealthMenuAction::CycleMoveTarget
					|| action == TeamHealthMenuAction::CycleMaxOthers)))
				rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
			line(y, rowColor, buf);
			y += lh;
			switch (kTeamHealthMenuItems[i].action) {
			case TeamHealthMenuAction::Toggle:
				y = SurfWrapDesign(y, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
				y += 4;
				break;
			case TeamHealthMenuAction::CycleMoveTarget:
				if (g_teamHudSel == kTeamHudSelSelf) {
					y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_fe21a36d, L"    自己的血条位置固定，不随本局角色变化"), MenuHintGap());
				} else if (g_teamHudSel < kTeamHudSelSelf) {
					const TeamHudSlot& sl = g_teamHudSlots[g_teamHudSel];
					if (sl.present && sl.name[0])
						swprintf_s(buf, 192, UiText(UiId::Text_42d1e19a, L"    局内：%s"), sl.name);
					else
						swprintf_s(buf, 192, UiText(UiId::Text_8d6518bf, L"    这一栏局内暂时没人，仍可先摆位置"));
					y = SurfWrapDesign(y, cMuted, buf, MenuHintGap());
				}
				y = SurfWrapDesign(y, RGB(180, 220, 255), UiText(UiId::Text_ce81b9c5, L"    方向键挪这一栏（按住连移，Shift 大步）"), MenuHintGap());
				break;
			case TeamHealthMenuAction::CycleStyle:
				y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_d7f71cb9, L"    经典 / 竞技条 / 极简 / 战术格"), MenuHintGap());
				y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_d6e1ecb1, L"    大数字 / 角色色 / 切角框"), MenuHintGap());
				break;
			case TeamHealthMenuAction::AdjustFont:
				y += 8;
				break;
			case TeamHealthMenuAction::CycleShow:
				y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_12b846d8, L"    只改这页屏幕血条；头顶血条、被控提示不受影响"), MenuHintGap());
				break;
			case TeamHealthMenuAction::CycleMaxOthers:
				y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_b1455e19, L"    不含自己；1~8，按玩家槽顺序截断多余队友"), MenuHintGap());
				break;
			default:
				break;
			}
		}
		footer();
	
}

