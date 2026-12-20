#pragma once
#include "shared/skeeto_client_perf_types.h"
#include "menu/pages/skeeto_custom_hud_hub_menu.h"
#include "settings/skeeto_glow_settings.h"
#include "menu/shell/skeeto_menu_page.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "menu/pages/skeeto_survivor_glow_menu_externs.h"
#include "shared/skeeto_ui_text.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

enum class SurvivorGlowMenuAction : unsigned char {
	SelectSurvivor,
	ToggleAlways,
	SelectBrightness,
	SelectBlur,
	ResetRenderValues,
	SelectStateColor,
	ResetStateColors,
};
struct SurvivorGlowMenuItem {
	UiId labelId;
	const wchar_t* label;
	SurvivorGlowMenuAction action;
	int valueIndex;
};
inline constexpr SurvivorGlowMenuItem kSurvivorGlowMenuItems[] = {
	{UiId::Text_13a3f87f, L"Nick 尼克", SurvivorGlowMenuAction::SelectSurvivor, 0},
	{UiId::Text_fb8ee8a6, L"Rochelle 罗谢尔", SurvivorGlowMenuAction::SelectSurvivor, 1},
	{UiId::Text_2db167d6, L"Coach 教练", SurvivorGlowMenuAction::SelectSurvivor, 2},
	{UiId::Text_979c5712, L"Ellis 艾利斯", SurvivorGlowMenuAction::SelectSurvivor, 3},
	{UiId::Text_5ee06449, L"Bill 比尔", SurvivorGlowMenuAction::SelectSurvivor, 4},
	{UiId::Text_efe5ac5b, L"Zoey 佐伊", SurvivorGlowMenuAction::SelectSurvivor, 5},
	{UiId::Text_960267f2, L"Francis 弗朗西斯", SurvivorGlowMenuAction::SelectSurvivor, 6},
	{UiId::Text_1c33624d, L"Louis 路易斯", SurvivorGlowMenuAction::SelectSurvivor, 7},
	{UiId::Text_a44ae3aa, L"[9] 常驻显示队友描边 %s", SurvivorGlowMenuAction::ToggleAlways, -1},
	{UiId::Text_0dbfc110, L"[1] %s描边亮度 【%d%%】", SurvivorGlowMenuAction::SelectBrightness, 0},
	{UiId::Text_097ea996, L"[2] %s描边柔化范围 【%d%%】", SurvivorGlowMenuAction::SelectBlur, 1},
	{UiId::Text_9ff5f540, L"[3] 两项恢复 100% 原值", SurvivorGlowMenuAction::ResetRenderValues, -1},
	{UiId::Text_7a6f89c0, L"被胆汁影响的感染者", SurvivorGlowMenuAction::SelectStateColor, 0},
	{UiId::Text_4adf48f8, L"近处物品", SurvivorGlowMenuAction::SelectStateColor, 1},
	{UiId::Text_192eeff5, L"被胆汁影响的生还者", SurvivorGlowMenuAction::SelectStateColor, 2},
	{UiId::Text_814b05ff, L"远处物品", SurvivorGlowMenuAction::SelectStateColor, 3},
	{UiId::Text_0548bbb1, L"危急生命状态生还者", SurvivorGlowMenuAction::SelectStateColor, 4},
	{UiId::Text_524074ac, L"[9] 五项颜色全部恢复启用前原值", SurvivorGlowMenuAction::ResetStateColors, -1},
};
inline constexpr int SurvivorGlowMenuItemCount() {
	return static_cast<int>(sizeof(kSurvivorGlowMenuItems) / sizeof(kSurvivorGlowMenuItems[0]));
}
inline constexpr int SurvivorGlowMenuPageCount() {
	return (SurvivorGlowMenuItemCount() + kMenuItemsPerPage - 1) / kMenuItemsPerPage;
}
inline constexpr bool SurvivorGlowMenuItemsValid() {
	if (SurvivorGlowMenuItemCount() != 18 || SurvivorGlowMenuPageCount() != 2
		|| kSurvivorGlowMenuItems[8].action != SurvivorGlowMenuAction::ToggleAlways
		|| kSurvivorGlowMenuItems[9].action != SurvivorGlowMenuAction::SelectBrightness
		|| kSurvivorGlowMenuItems[9].valueIndex != 0
		|| kSurvivorGlowMenuItems[10].action != SurvivorGlowMenuAction::SelectBlur
		|| kSurvivorGlowMenuItems[10].valueIndex != 1
		|| kSurvivorGlowMenuItems[11].action != SurvivorGlowMenuAction::ResetRenderValues
		|| kSurvivorGlowMenuItems[17].action != SurvivorGlowMenuAction::ResetStateColors) return false;
	for (int i = 0; i < 8; ++i)
		if (kSurvivorGlowMenuItems[i].action != SurvivorGlowMenuAction::SelectSurvivor
			|| kSurvivorGlowMenuItems[i].valueIndex != i) return false;
	for (int i = 0; i < kGlowStateCvarCount; ++i)
		if (kSurvivorGlowMenuItems[i + 12].action != SurvivorGlowMenuAction::SelectStateColor
			|| kSurvivorGlowMenuItems[i + 12].valueIndex != i) return false;
	return true;
}
static_assert(SurvivorGlowMenuItemsValid(), "survivor glow menu order or pagination needs review");
inline const SurvivorGlowMenuItem* SurvivorGlowMenuItemAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index >= 0 && index < SurvivorGlowMenuItemCount() ? &kSurvivorGlowMenuItems[index] : nullptr;
}
inline bool SurvivorGlowMenuCharacterPage(int subpage) {
	const SurvivorGlowMenuItem* first = SurvivorGlowMenuItemAt(subpage, 1);
	return first && first->action == SurvivorGlowMenuAction::SelectSurvivor;
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void SurvivorGlowMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageSurvivorGlow) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_825c906a, L"描边设置 (%d/2)"), g_menuSub + 1);
	line(10, cTitle, buf);
	rule();
	int y = 82;
	if (SurvivorGlowMenuCharacterPage(g_menuSub)) {
		line(48, cAdjust, UiText(UiId::Text_b2d70d11, L"按数字选择角色，再用 - / + 实时切换；服务器默认表示完全不覆盖。"));
		for (int i = 0; i < kTeamHudCharMax; ++i) {
			const SurvivorGlowMenuItem& item = kSurvivorGlowMenuItems[i];
			wchar_t value[80]{};
			SurvivorGlowDescribeW(item.valueIndex, value, 80);
			swprintf_s(buf, 192, L"[%d] %s%s 【%s】", i + 1,
				item.valueIndex == g_survivorGlowSel ? L"> " : L"",
				UiText(item.labelId, item.label), value);
			const int color = g_survivorGlowColor[item.valueIndex];
			const COLORREF row = color >= 0 ? RGB(color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF) : cMuted;
			line(y, row, buf);
			y += MenuDesignLineH() + MenuHintGap();
		}
		y += 2;
		const SurvivorGlowMenuItem* toggleItem = SurvivorGlowMenuItemAt(0, 9);
		swprintf_s(buf, 192, UiText(toggleItem->labelId, toggleItem->label), onoff(g_optSurvivorGlowAlways));
		MenuRenumberItem(buf, _countof(buf), 9);
		line(y, col(g_optSurvivorGlowAlways), buf);
		y += MenuDesignLineH() + MenuHintGap();
		y = SurfWrapDesign(y, cMuted,
			UiText(UiId::Text_4fa0bd38, L"复用原版描边，只固定队友描边透明度；不创建模型轮廓、不写实体。"), MenuHintGap());
		y = SurfWrapDesign(y, RGB(255, 205, 55),
			UiText(UiId::Text_0cc27bc1, L"考虑游戏平衡，写实模式下会限制此功能。"), MenuHintGap());
		y = SurfWrapDesign(y, cMuted,
			UiText(UiId::Text_74feaabf, L"控制台精确调色示例：skeeto_glow_bill 111 175 69；输入 default 恢复服务器默认。"),
			MenuHintGap());
	} else {
		line(48, cAdjust, UiText(UiId::Text_a101ed16, L"按数字选择项目，再用 - / + 调节；原值表示完全不接管该项。"));
		const SurvivorGlowMenuItem* brightnessItem = SurvivorGlowMenuItemAt(1, 1);
		swprintf_s(buf, 192, UiText(brightnessItem->labelId, brightnessItem->label),
			g_survivorGlowRenderSel == brightnessItem->valueIndex ? L"> " : L"", g_survivorGlowBrightnessPct);
		MenuRenumberItem(buf, _countof(buf), 1);
		line(y, cText, buf);
		y += MenuDesignLineH() + MenuHintGap();
		const SurvivorGlowMenuItem* blurItem = SurvivorGlowMenuItemAt(1, 2);
		swprintf_s(buf, 192, UiText(blurItem->labelId, blurItem->label),
			g_survivorGlowRenderSel == blurItem->valueIndex ? L"> " : L"", g_survivorGlowBlurPct);
		MenuRenumberItem(buf, _countof(buf), 2);
		line(y, cText, buf);
		y += MenuDesignLineH() + MenuHintGap();
		const SurvivorGlowMenuItem* resetRenderItem = SurvivorGlowMenuItemAt(1, 3);
		wcsncpy_s(buf, _countof(buf), UiText(resetRenderItem->labelId, resetRenderItem->label), _TRUNCATE);
		MenuRenumberItem(buf, _countof(buf), 3);
		line(y, cText, buf);
		y += MenuDesignLineH() + MenuHintGap();
		for (int i = 0; i < kGlowStateCvarCount; ++i) {
			const SurvivorGlowMenuItem& item = *SurvivorGlowMenuItemAt(1, i + 4);
			wchar_t value[72]{};
			GlowStateDescribeW(item.valueIndex, value, 72);
			swprintf_s(buf, 192, L"[%d] %s%s 【%s】", i + 4,
				g_survivorGlowRenderSel == item.valueIndex + 2 ? L"> " : L"",
				UiText(item.labelId, item.label), value);
			MenuRenumberItem(buf, _countof(buf), i + 4);
			const int color = g_glowStateColor[item.valueIndex];
			const COLORREF row = color >= 0
				? RGB(color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF) : cMuted;
			line(y, row, buf);
			y += MenuDesignLineH() + MenuHintGap();
		}
		const SurvivorGlowMenuItem* resetColorsItem = SurvivorGlowMenuItemAt(1, 9);
		wcsncpy_s(buf, _countof(buf), UiText(resetColorsItem->labelId, resetColorsItem->label), _TRUNCATE);
		MenuRenumberItem(buf, _countof(buf), 9);
		line(y + 2, cText, buf);
		y = SurfWrapDesign(y + MenuDesignLineH() + 8, cMuted,
			UiText(UiId::Text_2c679ba6, L"直接使用原版颜色 CVar；不改描边距离、透视规则或实体状态。"), MenuHintGap());
		y = SurfWrapDesign(y, cMuted,
			UiText(UiId::Text_27c0c340, L"各项独立于常态角色描边；关闭接管后立即恢复启用前的数值。"), MenuHintGap());
	}
	MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
	if (!g_menuLayoutDry) {
		const int pageCount = SurvivorGlowMenuPageCount();
		const wchar_t* tip = g_menuSub <= 0 ? UiText(UiId::Text_b825dd88, L"→ 下一页（→键）")
			: g_menuSub >= pageCount - 1 ? UiText(UiId::Text_465c2dbc, L"← 上一页（←键）")
			: UiText(UiId::Text_240b755c, L"←/→ 翻页（方向键）");
		static unsigned long s_glowPageTipFont = 0;
		static int s_glowPageTipFontEpoch = 0;
		const unsigned long useFont = MenuOutlineTipFont(&s_glowPageTipFont, &s_glowPageTipFontEpoch);
		const int tipY = MenuSy(g_menuFrameDesignH - MenuFooterReserve() - MenuDesignLineH());
		SurfTextAt(useFont, MenuSx(14), tipY, RGB(255, 56, 56), tip);
	}
	footerNav();
}

bool SurvivorGlowMenuKey(int digit);
bool SurvivorGlowMenuAdjust(int dir);