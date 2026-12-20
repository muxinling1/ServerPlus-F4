#pragma once
#include "bus/skeeto_host.h"
#include "killfeed/skeeto_killfeed_mod.h"
#include "killfeed/skeeto_killfeed_mod_externs.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "platform/skeeto_vgui_panel.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

enum class KillFeedMenuAction : unsigned char {
	Toggle, AdjustScale, ResetPosition, CycleSiLang, CycleSide, CycleStyle, CycleIconStyle,
};
struct KillFeedMenuItem { KillFeedMenuAction action; };
inline constexpr KillFeedMenuItem kKillFeedMenuItems[] = {
	{KillFeedMenuAction::Toggle}, {KillFeedMenuAction::AdjustScale}, {KillFeedMenuAction::ResetPosition},
	{KillFeedMenuAction::CycleSiLang}, {KillFeedMenuAction::CycleSide}, {KillFeedMenuAction::CycleStyle},
	{KillFeedMenuAction::CycleIconStyle},
};
static_assert(_countof(kKillFeedMenuItems) == 7 && _countof(kKillFeedMenuItems) <= kMenuItemsPerPage,
	"kill feed HUD settings must stay within one numbered page");

int KillFeedMenuPageCount();

template <class Line, class Rule, class Footer>
void KillFeedMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageKillFeed) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_685bc58c, L"击杀列表 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint,
		UiText(UiId::Text_b762874f, L"最多同时 5 条，默认右对齐。只记玩家、特感、女巫，不刷普通感染者。开启后关掉原版红色击杀记录，关掉后还原。"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kKillFeedMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kKillFeedMenuItems[i].action) {
		case KillFeedMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_4d19730f, L"[1] 显示击杀列表 HUD %s"), MenuOnOff(g_optKillFeed));
			rowColor = MenuToggleRgb(g_optKillFeed);
			break;
		case KillFeedMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::KillFeedScaleRow, L"[2] 整体 【%d%%】"), g_killFeedScale);
			rowColor = cAdjust;
			break;
		case KillFeedMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_de5c0f2e, L"[3] 复位位置（右上）"), _TRUNCATE);
			break;
		case KillFeedMenuAction::CycleSiLang:
			swprintf_s(buf, 192, UiText(UiId::Text_12d5572b, L"[4] 特感 / 导演标签语言 【%s】"),
				g_killFeedSiLang == 2 ? UiText(UiId::LanguageFollow, L"跟随界面") :
				(g_killFeedSiLang == 1 ? UiText(UiId::LanguageChinese, L"中文") : UiText(UiId::LanguageEnglish, L"英文")));
			rowColor = RGB(180, 220, 255);
			break;
		case KillFeedMenuAction::CycleSide:
			swprintf_s(buf, 192, UiText(UiId::Text_c1ea765b, L"[5] 对齐 【%s】"),
				g_killFeedSide ? UiText(UiId::Text_67756783, L"左对齐") : UiText(UiId::Text_c6c73a06, L"右对齐"));
			rowColor = RGB(180, 220, 255);
			break;
		case KillFeedMenuAction::CycleStyle:
			swprintf_s(buf, 192, UiText(UiId::KillFeedStyle, L"[6] 外观样式 【%s】"),
				g_optKillFeedStyle == 1 ? UiText(UiId::KillFeedStyleCs2, L"CS2")
					: UiText(UiId::KillFeedStyleClassic, L"经典"));
			rowColor = RGB(180, 220, 255);
			break;
		case KillFeedMenuAction::CycleIconStyle:
			swprintf_s(buf, 192, UiText(UiId::KillFeedIconStyle, L"[7] 武器图标样式 【%s】"),
				g_optKillFeedStyle == 1 ?
					(g_killFeedCs2ModIcons ? UiText(UiId::KillFeedIconStyleGame, L"游戏/模组")
						: UiText(UiId::KillFeedStyleCs2, L"CS2")) :
				g_killFeedIconStyle == 2 ? UiText(UiId::KillFeedIconStyleGameMirror, L"游戏模组（镜像）")
					: (g_killFeedIconStyle == 1 ? UiText(UiId::KillFeedIconStyleGame, L"游戏/模组")
						: UiText(UiId::KillFeedIconStyleNew, L"清晰剪影")));
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		const auto action = kKillFeedMenuItems[i].action;
		if (action == KillFeedMenuAction::AdjustScale || action == KillFeedMenuAction::CycleSiLang
			|| action == KillFeedMenuAction::CycleSide || action == KillFeedMenuAction::CycleStyle
			|| action == KillFeedMenuAction::CycleIconStyle)
			rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kKillFeedMenuItems[i].action == KillFeedMenuAction::AdjustScale) {
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 4;
		} else if (kKillFeedMenuItems[i].action == KillFeedMenuAction::CycleStyle) {
			y = SurfWrapDesign(y, cHint, UiText(UiId::KillFeedStyleHint,
				L"    经典保留玻璃短条；CS2 用切角漫画底、atlas 武器朝右、连杀与金色特殊击杀（事件可达时）。"), MenuHintGap());
			line(y, RGB(255, 205, 55), UiText(UiId::KillFeedStyleAssetHint,
				L"    CS2风格击杀列表需要更新预设素材包。"));
			y += lh + 4;
		} else if (kKillFeedMenuItems[i].action == KillFeedMenuAction::CycleIconStyle) {
			y = SurfWrapDesign(y, cHint,
				g_optKillFeedStyle == 1
					? UiText(UiId::KillFeedIconStyleCs2Hint, L"    游戏/模组沿用经典武器图标；缺图时使用 CS2 图标。")
					: UiText(UiId::KillFeedIconStyleHint,
						L"    游戏/模组与队友血条主武器同一套贴图路径（含工坊覆盖），镜像版把枪口翻向右侧；推击/火焰等无贴图时回退剪影。"),
				MenuHintGap());
		}
	}
	footer();
}

bool KillFeedHudMenuKey(int digit);
bool KillFeedHudMenuAdjust(int dir);