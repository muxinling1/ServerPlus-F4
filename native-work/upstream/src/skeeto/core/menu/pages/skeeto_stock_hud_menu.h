#pragma once
#include "menu/pages/skeeto_interact_scan_menu.h"
#include "hud/satellite/skeeto_stock_hud.h"
#include "hud/satellite/skeeto_killstreak_hud.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool StockHudMenuKey(int digit);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void HideVanillaHudMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageHideVanillaHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_a80afaac, L"隐藏原版 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_bc725cc0, L"按块藏，互不影响。关某一项只把那一块还原"), MenuHintGap());
	y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_cb8bb06b, L"不会藏插件数字菜单（Admin Menu / 投票等）"), MenuHintGap());
	y = SurfWrapDesign(y, cMuted,
		UiText(UiId::Text_66542e2f, L"    纯原版 HUD 也能藏；若仍看得见，进图后关菜单等几秒再试"), MenuHintGap());
	const int lh = MenuDesignLineH();
	for (int i = 0; i < SinglePageMenuItemCount(kHideVanillaHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kHideVanillaHudMenuItems[i].action) {
		case HideVanillaHudMenuAction::ToggleTeam:
			swprintf_s(buf, 192, UiText(UiId::Text_d85bfc98, L"[1] 队友框 / 血条 %s"), onoff(HudHideOptions().team));
			rowColor = col(HudHideOptions().team);
			break;
		case HideVanillaHudMenuAction::ToggleWep:
			swprintf_s(buf, 192, UiText(UiId::Text_a00ff4f2, L"[2] 武器图标和弹药 %s"), onoff(HudHideOptions().weapon));
			rowColor = col(HudHideOptions().weapon);
			break;
		case HideVanillaHudMenuAction::TogglePickup:
			swprintf_s(buf, 192, UiText(UiId::Text_17b4c466, L"[3] 雷达 / 速度表 / 计时器 %s"), onoff(HudHideOptions().pickup));
			rowColor = col(HudHideOptions().pickup);
			break;
		case HideVanillaHudMenuAction::ToggleProgress:
			swprintf_s(buf, 192, UiText(UiId::Text_8941259e, L"[4] 进度条（治疗/救援/使用） %s"), onoff(HudHideOptions().progress));
			rowColor = col(HudHideOptions().progress);
			break;
		case HideVanillaHudMenuAction::ToggleTips:
			swprintf_s(buf, 192, UiText(UiId::Text_c90536b7, L"[5] 提示条 %s"), onoff(HudHideOptions().tips));
			rowColor = col(HudHideOptions().tips);
			break;
		case HideVanillaHudMenuAction::ToggleAllCore: {
			const bool allOn = HudHideOptions().team && HudHideOptions().weapon && HudHideOptions().pickup;
			swprintf_s(buf, 192, UiText(UiId::Text_22ef69e5, L"[6] 全部%s"),
				allOn ? UiText(UiId::Text_b09cdc0e, L"关闭") : UiText(UiId::Text_08c78382, L"开启"));
			rowColor = col(allOn);
			break;
		}
		default:
			buf[0] = L'\0';
			rowColor = RGB(128, 128, 128);
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh;
		switch (kHideVanillaHudMenuItems[i].action) {
		case HideVanillaHudMenuAction::ToggleTeam:
			y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_3d0700bc, L"    原版左下角自己和队友的血条框"), MenuHintGap());
			break;
		case HideVanillaHudMenuAction::ToggleWep:
			y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_2cf9f641, L"    只藏画面，数字键切枪 / 用道具不受影响"), MenuHintGap());
			break;
		case HideVanillaHudMenuAction::TogglePickup:
			y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_4f6358ab, L"    藏 itempickup 里那一套（拾取提示会一起藏）"), MenuHintGap());
			break;
		case HideVanillaHudMenuAction::ToggleProgress:
			y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_9b135a4f, L"    原版屏幕下方进度条；默认关，不跟 SKT 倒地救援联动"), MenuHintGap());
			break;
		case HideVanillaHudMenuAction::ToggleTips:
			y = SurfWrapDesign(y, cMuted,
				UiText(UiId::Text_ddaf15e1, L"    仅藏操作键位提示/公告/队友危险/离开区域；不含游戏提示（惊扰女巫等），那种请在游戏设置关"),
				MenuHintGap());
			break;
		case HideVanillaHudMenuAction::ToggleAllCore:
			y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_484284f8, L"    只切换前三项；进度条/提示条请单独开"), MenuHintGap());
			break;
		default:
			break;
		}
	}
	footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void EmsHudMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cHudOff, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageEmsHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_4208449e, L"隐藏 EMS 脚本 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_da71bd51, L"改版服用 EMS 脚本 HUD 强制画的白字（HudScriptedMode）"), MenuHintGap());
	y = SurfWrapDesign(y, RGB(128, 128, 128), UiText(UiId::Text_02a480fa, L"不含：聊天、投票、Admin 菜单、原版血条/武器、SKT 自绘 HUD"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kEmsHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kEmsHudMenuItems[i].action) {
		case EmsHudMenuAction::ToggleHideScript:
			swprintf_s(buf, 192, UiText(UiId::Text_d7673bf6, L"[1] 隐藏 EMS 脚本 HUD %s"), onoff(HudHideOptions().script));
			rowColor = col(HudHideOptions().script);
			break;
		default:
			buf[0] = L'\0';
			rowColor = RGB(128, 128, 128);
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kEmsHudMenuItems[i].action == EmsHudMenuAction::ToggleHideScript)
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
	}
	footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void KillStreakHudMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageKillStreakHud)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::Text_7f599218, L"特感连杀 HUD  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::Text_50dac82e, L"两次特感击杀在设定窗口内视为连杀，第 3 杀起显示约 2 秒"), MenuHintGap());
for (int i = 0; i < SinglePageMenuItemCount(kKillStreakHudMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kKillStreakHudMenuItems[i].action) {
	case KillStreakHudMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::Text_7401dcb2, L"[1] 显示特感连杀 HUD %s"), onoff(g_optKillStreakHud));
		rowColor = col(g_optKillStreakHud);
		break;
	case KillStreakHudMenuAction::CycleWindow:
		if (g_killStreakWindowSec > 0)
			swprintf_s(buf, 192, UiText(UiId::Text_daec7718, L"[2] 连杀判定时间 【%d 秒】"), g_killStreakWindowSec);
		else
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_2e314c4b, L"[2] 连杀判定时间 【无】"), _TRUNCATE);
		rowColor = RGB(180, 220, 255);
		break;
	case KillStreakHudMenuAction::ToggleSound:
		swprintf_s(buf, 192, UiText(UiId::Text_f11ffb66, L"[3] 同步播放连杀音效 %s"), onoff(g_optKillStreakSound));
		rowColor = col(g_optKillStreakSound);
		break;
	case KillStreakHudMenuAction::CycleSoundFile: {
		wchar_t soundW[128]{};
		MultiByteToWideChar(CP_UTF8, 0, KillStreakSoundDisplayName(), -1, soundW, 128);
		if (!soundW[0]) wcsncpy_s(soundW, UiText(UiId::NoSelection, L"未选择"), _TRUNCATE);
		swprintf_s(buf, 192, UiText(UiId::Text_19937804, L"[4] 连杀音效 【%s】"), soundW[0] ? soundW : UiText(UiId::Text_3d33b46e, L"未选择"));
		rowColor = g_killStreakSound[0] ? cText : cMuted;
		break;
	}
	case KillStreakHudMenuAction::AdjustScale:
		swprintf_s(buf, 192, UiText(UiId::Text_0b10195e, L"[5] 整体 【%d%%】  `-`/`=`"), g_killStreakHudScale);
		rowColor = cAdjust;
		break;
	case KillStreakHudMenuAction::CycleStyle: {
		const int style = KillStreakHudStyle();
		const wchar_t* name = style == 1 ? UiText(UiId::InteractionTexture1, L"贴图样式 1")
			: style == 2 ? UiText(UiId::InteractionTexture2, L"贴图样式 2")
			: UiText(UiId::WorldNoticeStyleClassic, L"原版绘制");
		swprintf_s(buf, 192, UiText(UiId::KillStreakHudStyleRow, L"[7] 显示样式 【%s】"), name);
		break;
	}
	case KillStreakHudMenuAction::ResetPosition:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_95cf7b20, L"[6] 复位位置（上中）"), _TRUNCATE);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh + (digit <= 2 ? 8 : 12);
	if (kKillStreakHudMenuItems[i].action == KillStreakHudMenuAction::AdjustScale) {
		swprintf_s(buf, 192, UiText(UiId::Text_48b5fe2e, L"    标题字号 【%d】 Shift/Ctrl+`-`/`=`  数字字号 【%d】 Ctrl+`-`/`=`"),
			g_killStreakHudFontTitle, g_killStreakHudFontCount);
		line(y, cAdjust, buf);
		y += lh + 8;
	} else if (kKillStreakHudMenuItems[i].action == KillStreakHudMenuAction::ResetPosition) {
		line(y, RGB(180, 220, 255), UiText(UiId::Text_f52ce0f2, L"    方向键挪位置；音效目录 sound\\skeeto\\streak\\*.mp3"));
		y += lh + 8;
		y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_66b1aad3, L"    「无」表示不按时间中断连杀；HUD 与音效均默认关闭"), MenuHintGap());
	}
}
footerNav();
}

bool KillStreakHudMenuKey(int digit);
bool KillStreakHudMenuAdjust(int dir);

