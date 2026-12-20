#pragma once

// CF 动态准星独立页面：沿用旧 2.2.23-1 的独立入口与完整页面（9+3 项）。
#include "menu/shell/skeeto_menu_page.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "shared/skeeto_ui_text.h"
#include "bus/skeeto_proxy_bridge.h"
#include "view/skeeto_cf_xhair.h"
#include "view/skeeto_xhair_palette.h"
#include "skeeto_version.generated.h"
#include <Windows.h>
#include <algorithm>

enum class CfXhairMenuAction : unsigned char {
	Toggle,
	Style,
	Color,
	Size,
	Gap,
	ShotgunGap,
	ShotgunRing,
	Length,
	Thick,
	HitArt,
	HitTime,
	Reset,
};
struct CfXhairMenuItem {
	UiId id;
	const wchar_t* text;
	CfXhairMenuAction action;
};
static constexpr CfXhairMenuItem kCfXhairMenuItems[] = {
	{UiId::CfXhairToggle,    L"[1] CF 动态准星 %s",        CfXhairMenuAction::Toggle},
	{UiId::CfXhairHitArt,    L"[2] CF 原版命中贴图 %s",    CfXhairMenuAction::HitArt},
	{UiId::CfXhairStyle,     L"[3] 准星样式【%s】",         CfXhairMenuAction::Style},
	{UiId::CfXhairColor,     L"[4] 颜色【%s】",            CfXhairMenuAction::Color},
	{UiId::CfXhairSize,      L"[5] 大小【%d%%】",          CfXhairMenuAction::Size},
	{UiId::CfXhairGap,       L"[6] 基础间隙【%d】",         CfXhairMenuAction::Gap},
	{UiId::CfXhairShotgunGap,L"[7] 霰弹枪额外间隙【%d】",   CfXhairMenuAction::ShotgunGap},
	{UiId::CfXhairShotgunRing,L"[8] 霰弹圆形准星大小【%d%%】", CfXhairMenuAction::ShotgunRing},
	{UiId::CfXhairLength,    L"[9] 十字长度【%d】",         CfXhairMenuAction::Length},
	{UiId::CfXhairThick,     L"[1] 十字粗细【%d】",         CfXhairMenuAction::Thick},
	{UiId::CfXhairHitTime,   L"[2] 命中变红保持【%d 毫秒】", CfXhairMenuAction::HitTime},
	{UiId::CfXhairReset,     L"[3] 重置 CF 动态准星参数",   CfXhairMenuAction::Reset},
};
static_assert(_countof(kCfXhairMenuItems) == 12, "CF xhair menu must keep 9+3 layout");

// 数字键直接触发的动作（开关/循环/重置）；其余项进入选中后用左右键调整。
static constexpr bool CfXhairImmediateAction(CfXhairMenuAction action) {
	return action == CfXhairMenuAction::Toggle
		|| action == CfXhairMenuAction::Style
		|| action == CfXhairMenuAction::HitArt
		|| action == CfXhairMenuAction::HitTime
		|| action == CfXhairMenuAction::Reset;
}
static const CfXhairMenuItem* CfXhairMenuItemAt(int subpage, int digit) {
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	if (digit < 1 || index < 0 || index >= (int)_countof(kCfXhairMenuItems)) return nullptr;
	return &kCfXhairMenuItems[index];
}

bool CfXhairMenuKey(int digit);
bool CfXhairMenuAdjust(int dir);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void CfXhairMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cMuted, COLORREF cAdjust,
	OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageCfCrosshair) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::CfXhairTitle, L"CF 动态准星  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	const int begin = g_menuSub * kMenuItemsPerPage;
	const int end = (std::min)(begin + kMenuItemsPerPage, (int)_countof(kCfXhairMenuItems));
	for (int i = begin; i < end; ++i) {
		const int digit = i - begin + 1;
		const CfXhairMenuItem& item = kCfXhairMenuItems[i];
		const XhairTune& tune = CfXhairTuneRef();
		COLORREF rowColor = cText;
		buf[0] = L'\0';
		switch (item.action) {
		case CfXhairMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(item.id, item.text), onoff(CfXhairEnabled()));
			rowColor = col(CfXhairEnabled());
			break;
		case CfXhairMenuAction::Style:
			swprintf_s(buf, 192, UiText(item.id, item.text), CfXhairStyleName(CfXhairStyle()));
			break;
		case CfXhairMenuAction::Color:
			swprintf_s(buf, 192, UiText(item.id, item.text), kXhairColorNames[tune.color]);
			rowColor = kXhairColorRgb[tune.color];
			break;
		case CfXhairMenuAction::Size:
			swprintf_s(buf, 192, UiText(item.id, item.text), tune.size);
			break;
		case CfXhairMenuAction::Gap:
			swprintf_s(buf, 192, UiText(item.id, item.text), tune.gap);
			break;
		case CfXhairMenuAction::ShotgunGap:
			swprintf_s(buf, 192, UiText(item.id, item.text), CfXhairShotgunGap());
			break;
		case CfXhairMenuAction::ShotgunRing:
			swprintf_s(buf, 192, UiText(item.id, item.text), CfXhairShotgunRing());
			break;
		case CfXhairMenuAction::Length:
			swprintf_s(buf, 192, UiText(item.id, item.text), tune.length);
			break;
		case CfXhairMenuAction::Thick:
			swprintf_s(buf, 192, UiText(item.id, item.text), tune.thick);
			break;
		case CfXhairMenuAction::HitArt:
			swprintf_s(buf, 192, UiText(item.id, item.text), onoff(CfXhairArt()));
			rowColor = col(CfXhairArt());
			break;
		case CfXhairMenuAction::HitTime:
			swprintf_s(buf, 192, UiText(item.id, item.text), CfXhairHold());
			break;
		case CfXhairMenuAction::Reset:
		default:
			wcsncpy_s(buf, 192, UiText(item.id, item.text), _TRUNCATE);
			break;
		}
		if (!CfXhairImmediateAction(item.action))
			rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 2;
	}
	pageNav(MenuPageCountForItems((int)_countof(kCfXhairMenuItems)));
	footerNav();
}
