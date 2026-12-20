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

enum class VoiceHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct VoiceHudMenuItem { VoiceHudMenuAction action; };
inline constexpr VoiceHudMenuItem kVoiceHudMenuItems[] = {
	{VoiceHudMenuAction::Toggle}, {VoiceHudMenuAction::AdjustScale}, {VoiceHudMenuAction::ResetPosition},
};
static_assert(_countof(kVoiceHudMenuItems) == 3 && _countof(kVoiceHudMenuItems) <= kMenuItemsPerPage,
	"voice HUD settings must stay within one numbered page");

enum class BwSelfHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition, ToggleStyle };
struct BwSelfHudMenuItem { BwSelfHudMenuAction action; };
inline constexpr BwSelfHudMenuItem kBwSelfHudMenuItems[] = {
	{BwSelfHudMenuAction::Toggle}, {BwSelfHudMenuAction::AdjustScale}, {BwSelfHudMenuAction::ResetPosition},
	{BwSelfHudMenuAction::ToggleStyle},
};
static_assert(_countof(kBwSelfHudMenuItems) == 4 && _countof(kBwSelfHudMenuItems) <= kMenuItemsPerPage,
	"bw self HUD settings must stay within one numbered page");

int VoiceHudMenuPageCount();
int BwSelfHudMenuPageCount();
bool VoiceHudMenuKey(int digit);
bool VoiceHudMenuAdjust(int dir);

template <class Line, class Rule, class Footer>
void VoiceHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageVoiceHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_cafe7614, L"开麦提示 HUD  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf); rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::Text_3b5bcc7a, L"自己按麦、队友按麦都会显示。原版同一套开麦状态，喇叭 + 玩家 ID，没有底框。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kVoiceHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kVoiceHudMenuItems[i].action) {
			case VoiceHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_580cf7b3, L"[1] 显示开麦提示 HUD %s"), MenuOnOff(g_optVoiceHud));
				rowColor = MenuToggleRgb(g_optVoiceHud);
				break;
			case VoiceHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_21a3e2e2, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift+`-`/`=`"),
					g_voiceHudScale, g_voiceHudFont);
				rowColor = cAdjust;
				break;
			case VoiceHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_3b22a7a9, L"[3] 复位位置（准星下方）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kVoiceHudMenuItems[i].action == VoiceHudMenuAction::AdjustScale) {
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 4;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void BwSelfHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageBwSelfHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::BwSelfHudPage, L"自己二倒黑白提示  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf); rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::BwSelfHudHint, L"    自己处于二倒黑白时显示裂心，恢复后消失；图标样式不影响队友提示。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kBwSelfHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kBwSelfHudMenuItems[i].action) {
			case BwSelfHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::BwSelfHudToggle, L"[1] 显示自己二倒黑白提示 HUD %s"), MenuOnOff(g_optBwSelfHud));
				rowColor = MenuToggleRgb(g_optBwSelfHud);
				break;
			case BwSelfHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::BwSelfHudScale, L"[2] 整体 【%d%%】  `-`/`=`"), g_bwSelfHudScale);
				rowColor = cAdjust;
				break;
			case BwSelfHudMenuAction::ToggleStyle: {
				const bool texture = (g_worldNoticeTextureStyles & WorldNoticeBadgeBit(WorldNoticeBadge::SelfBlackWhite)) != 0;
				const wchar_t* style = texture
					? UiText(UiId::WorldNoticeStyleTexture, L"贴图")
					: UiText(UiId::WorldNoticeStyleClassic, L"原版绘制");
				swprintf_s(buf, 192, UiText(UiId::BwSelfHudIconStyle, L"[4] 图标样式 【%s】"), style);
				rowColor = cAdjust;
				break;
			}
			case BwSelfHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::BwSelfHudResetPos, L"[3] 复位位置（准星下方）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kBwSelfHudMenuItems[i].action == BwSelfHudMenuAction::AdjustScale) {
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 4;
			}
		}
		footer();
	
}

