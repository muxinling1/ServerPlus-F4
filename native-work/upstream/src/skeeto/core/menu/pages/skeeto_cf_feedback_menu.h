#pragma once

// CF 生化/挑战击杀反馈独立页面：沿用旧 2.2.23-1 的 18 项 2 页布局。
#include "menu/shell/skeeto_menu_page.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "shared/skeeto_ui_text.h"
#include "bus/skeeto_proxy_bridge.h"
#include "clientux/combat/skeeto_cf_feedback_runtime.h"
#include "skeeto_version.generated.h"
#include <Windows.h>
#include <algorithm>

enum class CfFeedbackMenuAction : unsigned char {
	Enabled, Mode, Scope,
	BioStarSize, BioFlight, ChallengeStarSize, ChallengeFlight,
	SideSize, SideX, SideY, EnergySize, EnergyX, EnergyY,
	BadgeSize, BadgeX, BadgeY, Defense, Preview, Reset,
};
struct CfFeedbackMenuItem {
	UiId id;
	const wchar_t* text;
	CfFeedbackMenuAction action;
};
static constexpr CfFeedbackMenuItem kCfFeedbackMenuItems[] = {
	{UiId::CfHudEnabled,          L"[1] 生化／挑战反馈 %s",      CfFeedbackMenuAction::Enabled},
	{UiId::CfHudMode,             L"[2] 反馈模式 【%s】",        CfFeedbackMenuAction::Mode},
	{UiId::CfHudDefense,          L"[3] 防化服提示 【%s】",      CfFeedbackMenuAction::Defense},
	{UiId::CfHudScope,            L"[4] 生效目标 【%s】",        CfFeedbackMenuAction::Scope},
	{UiId::CfHudStarSize,         L"[3] 生化星点大小 【%d%%】",  CfFeedbackMenuAction::BioStarSize},
	{UiId::CfHudFlight,           L"[4] 生化飞行速度 【%d%%】",  CfFeedbackMenuAction::BioFlight},
	{UiId::CfHudChallengeStarSize,L"[5] 挑战星点大小 【%d%%】",  CfFeedbackMenuAction::ChallengeStarSize},
	{UiId::CfHudChallengeFlight,  L"[6] 挑战飞行速度 【%d%%】",  CfFeedbackMenuAction::ChallengeFlight},
	{UiId::CfHudSideSize,         L"[7] 右侧爆分大小 【%d%%】",  CfFeedbackMenuAction::SideSize},
	{UiId::CfHudSideX,            L"[8] 右侧爆分横向 【%d%%】",  CfFeedbackMenuAction::SideX},
	{UiId::CfHudSideY,            L"[9] 右侧爆分纵向 【%d%%】",  CfFeedbackMenuAction::SideY},
	{UiId::CfHudEnergySize,       L"[1] 能量槽大小 【%d%%】",    CfFeedbackMenuAction::EnergySize},
	{UiId::CfHudEnergyX,          L"[2] 能量槽横向 【%d%%】",    CfFeedbackMenuAction::EnergyX},
	{UiId::CfHudEnergyY,          L"[3] 能量槽纵向 【%d%%】",    CfFeedbackMenuAction::EnergyY},
	{UiId::CfHudBadgeSize,        L"[4] 千伤徽章大小 【%d%%】",  CfFeedbackMenuAction::BadgeSize},
	{UiId::CfHudBadgeX,           L"[5] 千伤徽章横向 【%d%%】",  CfFeedbackMenuAction::BadgeX},
	{UiId::CfHudBadgeY,           L"[6] 千伤徽章纵向 【%d%%】",  CfFeedbackMenuAction::BadgeY},
	{UiId::CfHudPreview,          L"[8] 预览位置与动画",         CfFeedbackMenuAction::Preview},
	{UiId::CfHudReset,            L"[9] 重置 CF HUD 布局",       CfFeedbackMenuAction::Reset},
};
static_assert(_countof(kCfFeedbackMenuItems) == 19, "CF feedback menu item count");
static_assert((18 + kMenuItemsPerPage - 1) / kMenuItemsPerPage == 2, "CF feedback menu must be 2 pages");

// 数字键直接触发：模式/目标循环、防化服开关、预览、重置；其余数值项选中后左右键调整。
static constexpr bool CfFeedbackImmediateAction(CfFeedbackMenuAction action) {
	return action == CfFeedbackMenuAction::Enabled
		|| action == CfFeedbackMenuAction::Mode
		|| action == CfFeedbackMenuAction::Scope
		|| action == CfFeedbackMenuAction::Defense
		|| action == CfFeedbackMenuAction::Preview
		|| action == CfFeedbackMenuAction::Reset;
}
static const CfFeedbackMenuItem* CfFeedbackMenuItemAt(int subpage, int digit) {
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	if (digit < 1 || index < 0 || index >= (int)_countof(kCfFeedbackMenuItems)) return nullptr;
	return &kCfFeedbackMenuItems[index];
}
// 位置字段（横向/纵向）步长 1、范围 0-100；大小/速度字段步长 5、范围 30-250。
static bool CfFeedbackIsPosition(CfFeedbackMenuAction action) {
	return action == CfFeedbackMenuAction::SideX || action == CfFeedbackMenuAction::SideY
		|| action == CfFeedbackMenuAction::EnergyX || action == CfFeedbackMenuAction::EnergyY
		|| action == CfFeedbackMenuAction::BadgeX || action == CfFeedbackMenuAction::BadgeY;
}
static int* CfFeedbackValuePtr(CfFeedbackMenuAction action) {
	switch (action) {
	case CfFeedbackMenuAction::BioStarSize: return &g_cfBioStarSize;
	case CfFeedbackMenuAction::BioFlight: return &g_cfBioFlightSpeed;
	case CfFeedbackMenuAction::ChallengeStarSize: return &g_cfChallengeStarSize;
	case CfFeedbackMenuAction::ChallengeFlight: return &g_cfChallengeFlightSpeed;
	case CfFeedbackMenuAction::SideSize: return &g_cfSideSize;
	case CfFeedbackMenuAction::SideX: return &g_cfSideX;
	case CfFeedbackMenuAction::SideY: return &g_cfSideY;
	case CfFeedbackMenuAction::EnergySize: return &g_cfEnergySize;
	case CfFeedbackMenuAction::EnergyX: return &g_cfEnergyX;
	case CfFeedbackMenuAction::EnergyY: return &g_cfEnergyY;
	case CfFeedbackMenuAction::BadgeSize: return &g_cfBadgeSize;
	case CfFeedbackMenuAction::BadgeX: return &g_cfBadgeX;
	case CfFeedbackMenuAction::BadgeY: return &g_cfBadgeY;
	default: return nullptr;
	}
}

bool CfFeedbackMenuKey(int digit);
bool CfFeedbackMenuAdjust(int dir);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void CfFeedbackMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cMuted, COLORREF cAdjust,
	OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageCfFeedback) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::CfHudTitle, L"CF 生化/挑战击杀反馈  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	const int begin = g_menuSub * kMenuItemsPerPage;
	const int end = (std::min)(begin + kMenuItemsPerPage, (int)_countof(kCfFeedbackMenuItems));
	for (int i = begin; i < end; ++i) {
		const int digit = i - begin + 1;
		const CfFeedbackMenuItem& item = kCfFeedbackMenuItems[i];
		COLORREF rowColor = cText;
		buf[0] = L'\0';
		switch (item.action) {
		case CfFeedbackMenuAction::Enabled:
			swprintf_s(buf, 192, UiText(item.id, item.text), onoff(g_cfFeedbackMode != 0));
			rowColor = col(g_cfFeedbackMode != 0);
			break;
		case CfFeedbackMenuAction::Mode: {
			if (!g_cfFeedbackMode) rowColor = cMuted;
			const wchar_t* names[] = {
				UiText(UiId::CfHudArena, L"关闭"),
				UiText(UiId::CfHudBio, L"生化"),
				UiText(UiId::CfHudChallenge, L"挑战")};
			swprintf_s(buf, 192, UiText(item.id, item.text), names[g_cfFeedbackMode]);
			break;
		}
		case CfFeedbackMenuAction::Scope: {
			const wchar_t* names[] = {
				UiText(UiId::CfHudAll, L"普通和特感"),
				UiText(UiId::CfHudCommon, L"仅普通感染者"),
				UiText(UiId::CfHudSpecial, L"仅特殊感染者")};
			swprintf_s(buf, 192, UiText(item.id, item.text), names[g_cfFeedbackScope]);
			break;
		}
		case CfFeedbackMenuAction::Defense:
			swprintf_s(buf, 192, UiText(item.id, item.text), onoff(g_cfDefense));
			rowColor = col(g_cfDefense);
			break;
		case CfFeedbackMenuAction::Preview:
		case CfFeedbackMenuAction::Reset:
			wcsncpy_s(buf, 192, UiText(item.id, item.text), _TRUNCATE);
			break;
		default: {
			int* v = CfFeedbackValuePtr(item.action);
			swprintf_s(buf, 192, UiText(item.id, item.text), v ? *v : 0);
			break;
		}
		}
		if (!CfFeedbackImmediateAction(item.action))
			rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 2;
	}
	footerNav();
	pageNav(MenuPageCountForItems((int)_countof(kCfFeedbackMenuItems)));
}
