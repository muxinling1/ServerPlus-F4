#pragma once
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "settings/skeeto_client_visual_settings.h"
#include "clientux/combat/skeeto_client_dmg_num_externs.h"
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

enum class ClientDmgNumMenuAction : unsigned char { Toggle, CycleSize, CycleCritThresh, CycleCritThresh2, CycleMotion };
struct ClientDmgNumMenuItem { ClientDmgNumMenuAction action; };
inline constexpr ClientDmgNumMenuItem kClientDmgNumMenuItems[] = {
	{ClientDmgNumMenuAction::Toggle}, {ClientDmgNumMenuAction::CycleSize},
	{ClientDmgNumMenuAction::CycleCritThresh}, {ClientDmgNumMenuAction::CycleCritThresh2},
	{ClientDmgNumMenuAction::CycleMotion},
};
static_assert(_countof(kClientDmgNumMenuItems) == 5 && _countof(kClientDmgNumMenuItems) <= kMenuItemsPerPage,
	"client damage number settings must stay within one numbered page");

int ClientDmgNumMenuPageCount();
bool ClientDmgNumMenuKey(int digit);
bool ClientDmgNumMenuAdjust(int dir);

template <class Line, class Rule, class Footer>
void ClientDmgNumMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageClientDmgNum) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::ClientDmgNumPageTitle, L"伤害数字"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::ClientDmgNumPageHint, L"在特感和 Boss 模型旁显示伤害"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kClientDmgNumMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kClientDmgNumMenuItems[i].action) {
			case ClientDmgNumMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::ClientDmgNumToggle, L"[1] 伤害数字 %s"), MenuOnOff(g_optClientDmgNum));
				rowColor = MenuToggleRgb(g_optClientDmgNum);
				break;
			case ClientDmgNumMenuAction::CycleSize:
				swprintf_s(buf, 192, UiText(UiId::ClientDmgNumSize, L"[2] 数字大小：%d 像素（-/+ 调节）"), ClientDmgNumFontPx());
				rowColor = cAdjust;
				break;
			case ClientDmgNumMenuAction::CycleCritThresh: {
				const int thr = ClientDmgCritThreshValue();
				wchar_t thrBuf[32]{};
				const wchar_t* thrLabel;
				if (thr <= 0)
					thrLabel = UiText(UiId::DmgCritThreshOff, L"关");
				else {
					swprintf_s(thrBuf, 32, UiText(UiId::DmgCritThreshGe, L"≥%d"), thr);
					thrLabel = thrBuf;
				}
				swprintf_s(buf, 192, UiText(UiId::DmgCritThreshPageRow, L"[3] 暴击阈值1 %s"), thrLabel);
				break;
			}
			case ClientDmgNumMenuAction::CycleCritThresh2:
				swprintf_s(buf, 192, UiText(UiId::DmgCritThresh2PageRow, L"[4] 暴击阈值2 >%d"), ClientDmgCritThresh2Value());
				break;
			case ClientDmgNumMenuAction::CycleMotion: {
				const wchar_t* labels[] = {
					UiText(UiId::DmgMotionScatter, L"散开"),
					UiText(UiId::DmgMotionRise, L"向上飘"),
					UiText(UiId::DmgMotionDrift, L"斜向飘"),
					UiText(UiId::DmgMotionStill, L"原位淡出"),
				};
				swprintf_s(buf, 192, UiText(UiId::DmgMotionRow, L"[5] 运动轨迹 %s（-/+ 调节）"),
					labels[static_cast<int>(g_dmgNumMotion)]);
				rowColor = cAdjust;
				break;
			}
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			switch (kClientDmgNumMenuItems[i].action) {
			case ClientDmgNumMenuAction::Toggle:
				y = SurfWrapDesign(y - 4, cMuted, UiText(UiId::ClientDmgNumToggleHint, L"    总开关。关闭暴击样式不影响伤害数字本身"), MenuHintGap());
				break;
			case ClientDmgNumMenuAction::CycleSize:
				y = SurfWrapDesign(y - 4, cMuted, UiText(UiId::ClientDmgNumSizeHint, L"    暴击样式会按比例放大"), MenuHintGap());
				break;
			case ClientDmgNumMenuAction::CycleCritThresh:
				y = SurfWrapDesign(y - 4, cMuted, UiText(UiId::DmgCritThreshDesc, L"    显示值达到阈值时用暴击样式，不是爆头判定"), MenuHintGap());
				break;
			case ClientDmgNumMenuAction::CycleCritThresh2:
				y = SurfWrapDesign(y - 4, cMuted, UiText(UiId::DmgCritThresh2Desc, L"    超过阈值2：140%大小、红色、数字后加 !!!"), MenuHintGap());
				break;
			default:
				break;
			}
		}
		y = SurfWrapDesign(y, cMuted, UiText(UiId::DmgCritThreshOrderHint, L"    第二档不低于第一档；第一档选关时，两档均关闭"), MenuHintGap());
		footer();
	
}

