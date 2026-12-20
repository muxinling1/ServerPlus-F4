#pragma once
#include "hud/shared/skeeto_interaction_skin.h"
#include "menu/pages/skeeto_interaction_style_menu.h"
#include "settings/skeeto_cap_hud_settings.h"
#include "hud/satellite/skeeto_hud.h"
#include "hud/satellite/skeeto_satellite_hud_externs.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

#ifndef SKEETO_POS_SCALE_HUD_MENU_ITEM_DEFINED
#define SKEETO_POS_SCALE_HUD_MENU_ITEM_DEFINED
enum class PosScaleHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct PosScaleHudMenuItem { PosScaleHudMenuAction action; };
#endif

inline constexpr PosScaleHudMenuItem kRescueProgressHudMenuItems[] = {
	{PosScaleHudMenuAction::Toggle}, {PosScaleHudMenuAction::AdjustScale}, {PosScaleHudMenuAction::ResetPosition},
};

enum class ControlHudMenuAction : unsigned char {
	Toggle, AdjustScale, ResetPosition, CycleCapHunter, CycleCapJockey, CycleCapSmoker, CycleCapCharger,
};
struct ControlHudMenuItem { ControlHudMenuAction action; };
inline constexpr ControlHudMenuItem kControlHudMenuItems[] = {
	{ControlHudMenuAction::Toggle}, {ControlHudMenuAction::AdjustScale}, {ControlHudMenuAction::ResetPosition},
	{ControlHudMenuAction::CycleCapHunter}, {ControlHudMenuAction::CycleCapJockey},
	{ControlHudMenuAction::CycleCapSmoker}, {ControlHudMenuAction::CycleCapCharger},
};
static_assert(_countof(kControlHudMenuItems) == 7 && _countof(kControlHudMenuItems) <= kMenuItemsPerPage,
	"control HUD settings must stay within one numbered page");

enum class InteractHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition, CycleStyle };
struct InteractHudMenuItem { InteractHudMenuAction action; };
inline constexpr InteractHudMenuItem kInteractHudMenuItems[] = {
	{InteractHudMenuAction::Toggle}, {InteractHudMenuAction::AdjustScale}, {InteractHudMenuAction::ResetPosition},
	{InteractHudMenuAction::CycleStyle},
};
static_assert(_countof(kInteractHudMenuItems) == 4 && _countof(kInteractHudMenuItems) <= kMenuItemsPerPage,
	"interact HUD settings must stay within one numbered page");

int ControlHudMenuPageCount();
int RescueProgressHudMenuPageCount();
int InteractHudMenuPageCount();

template <class Line, class Rule, class Footer>
void ControlHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageControlHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_7df5a6ec, L"被控信息  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_64ef1a27, L"有人被特感控住才显示。例：Ellis（2）被 Hunter 扑倒"), MenuHintGap());
	static const wchar_t* kCapMenuNames[4] = { L"Hunter", L"Jockey", L"Smoker", L"Charger" };
	for (int i = 0; i < SinglePageMenuItemCount(kControlHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kControlHudMenuItems[i].action) {
		case ControlHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_afae46e6, L"[1] 显示被控 HUD %s"), MenuOnOff(g_capHudSettings.enabled));
			rowColor = MenuToggleRgb(g_capHudSettings.enabled);
			break;
		case ControlHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
				g_capHudSettings.scale, g_capHudSettings.font);
			rowColor = cAdjust;
			break;
		case ControlHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
			break;
		case ControlHudMenuAction::CycleCapHunter:
			swprintf_s(buf, 192, UiText(UiId::Text_8429ffc1, L"[%d] %s 背景 【%s】"), digit, kCapMenuNames[0], CapHudColorName(0));
			rowColor = CapHudColor(kTeamCapHunter);
			break;
		case ControlHudMenuAction::CycleCapJockey:
			swprintf_s(buf, 192, UiText(UiId::Text_8429ffc1, L"[%d] %s 背景 【%s】"), digit, kCapMenuNames[1], CapHudColorName(1));
			rowColor = CapHudColor(kTeamCapJockey);
			break;
		case ControlHudMenuAction::CycleCapSmoker:
			swprintf_s(buf, 192, UiText(UiId::Text_8429ffc1, L"[%d] %s 背景 【%s】"), digit, kCapMenuNames[2], CapHudColorName(2));
			rowColor = CapHudColor(kTeamCapSmoker);
			break;
		case ControlHudMenuAction::CycleCapCharger:
			swprintf_s(buf, 192, UiText(UiId::Text_8429ffc1, L"[%d] %s 背景 【%s】"), digit, kCapMenuNames[3], CapHudColorName(3));
			rowColor = CapHudColor(kTeamCapCharger);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kControlHudMenuItems[i].action == ControlHudMenuAction::Toggle) {
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
		}
	}
	footer();
}

template <class Line, class Rule, class Footer>
void RescueProgressHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageRescueProgressHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_97dfa3cf, L"倒地救援  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_b9874f05, L"有人倒地正在被救才显示，和队友血条里那条互不影响"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kRescueProgressHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kRescueProgressHudMenuItems[i].action) {
		case PosScaleHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_9aae33fe, L"[1] 显示救援 HUD %s"), MenuOnOff(g_optReviveHud));
			rowColor = MenuToggleRgb(g_optReviveHud);
			break;
		case PosScaleHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
				g_revHudScale, g_revHudFont);
			rowColor = cAdjust;
			break;
		case PosScaleHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kRescueProgressHudMenuItems[i].action == PosScaleHudMenuAction::Toggle) {
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
		}
	}
	footer();
}

template <class Line, class Rule, class Footer>
void InteractHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageInteractHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::TextInteractHudPage, L"互动进度  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::TextInteractHudHint, L"    自己正在救人、治疗、灌油等互动时显示进度条与剩余秒数；未在互动时不显示"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kInteractHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kInteractHudMenuItems[i].action) {
		case InteractHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::TextInteractHud, L"[1] 显示互动进度 HUD %s"), MenuOnOff(g_optInteractHud));
			rowColor = MenuToggleRgb(g_optInteractHud);
			break;
		case InteractHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::TextInteractHudScale, L"[2] 整体大小 【%d%%】  `-`/`=`"), g_interactHudScale);
			rowColor = cAdjust;
			break;
		case InteractHudMenuAction::CycleStyle:
			swprintf_s(buf, 192, L"[%d] %s [%s]", digit,
				UiText(UiId::InteractionBarStyle, L"进度条样式"), InteractionStyleName(g_selfInteractionStyle));
			rowColor = cAdjust;
			break;
		case InteractHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		switch (kInteractHudMenuItems[i].action) {
		case InteractHudMenuAction::Toggle:
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
			break;
		default:
			break;
		}
	}
	footer();
}

bool ControlHudMenuKey(int digit);
bool RescueProgressHudMenuKey(int digit);
bool InteractHudMenuKey(int digit);
bool SatelliteHudMenuAdjust(int dir);

// WAVE4
enum class AdrenalineHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct AdrenalineHudMenuItem { AdrenalineHudMenuAction action; };
inline constexpr AdrenalineHudMenuItem kAdrenalineHudMenuItems[] = {
	{AdrenalineHudMenuAction::Toggle}, {AdrenalineHudMenuAction::AdjustScale}, {AdrenalineHudMenuAction::ResetPosition},
};
static_assert(_countof(kAdrenalineHudMenuItems) == 3 && _countof(kAdrenalineHudMenuItems) <= kMenuItemsPerPage,
	"adrenaline HUD settings must stay within one numbered page");

enum class ShoveHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition, ToggleTexture };
struct ShoveHudMenuItem { ShoveHudMenuAction action; };
inline constexpr ShoveHudMenuItem kShoveHudMenuItems[] = {
	{ShoveHudMenuAction::Toggle}, {ShoveHudMenuAction::AdjustScale}, {ShoveHudMenuAction::ResetPosition},
	{ShoveHudMenuAction::ToggleTexture},
};
static_assert(_countof(kShoveHudMenuItems) == 4 && _countof(kShoveHudMenuItems) <= kMenuItemsPerPage,
	"shove HUD settings must stay within one numbered page");

enum class HazardHudMenuAction : unsigned char {
	ToggleMolotov, ToggleBile, ToggleSpitter, AdjustScale, ResetPosition,
};
struct HazardHudMenuItem { HazardHudMenuAction action; };
inline constexpr HazardHudMenuItem kHazardHudMenuItems[] = {
	{HazardHudMenuAction::ToggleMolotov}, {HazardHudMenuAction::ToggleBile}, {HazardHudMenuAction::ToggleSpitter},
	{HazardHudMenuAction::AdjustScale}, {HazardHudMenuAction::ResetPosition},
};
static_assert(_countof(kHazardHudMenuItems) == 5 && _countof(kHazardHudMenuItems) <= kMenuItemsPerPage,
	"hazard HUD settings must stay within one numbered page");

int AdrenalineHudMenuPageCount();
int ShoveHudMenuPageCount();
int HazardHudMenuPageCount();
bool AdrenalineHudMenuKey(int digit);
bool ShoveHudMenuKey(int digit);
bool HazardHudMenuKey(int digit);
bool SatelliteHudMenuAdjust(int dir);

template <class Line, class Rule, class Footer>
void AdrenalineHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageAdrenalineHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_23f114dd, L"肾上腺素持续  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_f8a671d1, L"效果生效时才显示。安瓿液面跟剩余时间走"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kAdrenalineHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kAdrenalineHudMenuItems[i].action) {
			case AdrenalineHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_60820404, L"[1] 显示肾上腺素 HUD %s"), MenuOnOff(g_optAdrenHud));
				rowColor = MenuToggleRgb(g_optAdrenHud);
				break;
			case AdrenalineHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
					g_adrenHudScale, g_adrenHudFont);
				rowColor = cAdjust;
				break;
			case AdrenalineHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			switch (kAdrenalineHudMenuItems[i].action) {
			case AdrenalineHudMenuAction::Toggle:
				y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 12;
				break;
			default:
				break;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void ShoveHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageShoveHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_234be0da, L"推击冷却 / 疲劳  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_3729920e, L"有惩罚或冷却时才显示。钻石格=疲劳进度，灯芯=下次可推"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kShoveHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kShoveHudMenuItems[i].action) {
			case ShoveHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_156ccf36, L"[1] 显示推击 HUD %s"), MenuOnOff(g_optShoveHud));
				rowColor = MenuToggleRgb(g_optShoveHud);
				break;
			case ShoveHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
					g_shoveHudScale, g_shoveHudFont);
				rowColor = cAdjust;
				break;
			case ShoveHudMenuAction::ToggleTexture:
				swprintf_s(buf, _countof(buf), UiText(UiId::ShoveHudStyle, L"[4] 显示样式 %s"),
					g_shoveHudTexture ? UiText(UiId::MateAlertStyleTexture, L"贴图")
						: UiText(UiId::WorldNoticeStyleClassic, L"原版绘制"));
				break;
			case ShoveHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			switch (kShoveHudMenuItems[i].action) {
			case ShoveHudMenuAction::Toggle:
				y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 12;
				break;
			default:
				break;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void HazardHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageHazardHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_c1b19094, L"地面危险持续时间  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_0ce9617f, L"现场凭证条：地面危险生成后开始倒计时"), MenuHintGap());
		y = SurfWrapDesign(y, RGB(255, 220, 80), UiText(UiId::Text_567ea77b, L"    燃烧瓶和胆汁瓶须同时开启「投掷物落点预览」；酸液直接监听落地事件"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kHazardHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kHazardHudMenuItems[i].action) {
			case HazardHudMenuAction::ToggleMolotov:
				swprintf_s(buf, 192, UiText(UiId::Text_f84ea730, L"[1] 燃烧瓶地面倒计时 %s"), MenuOnOff(g_optHazMolotov));
				rowColor = MenuToggleRgb(g_optHazMolotov);
				break;
			case HazardHudMenuAction::ToggleBile:
				swprintf_s(buf, 192, UiText(UiId::Text_5c2a7d50, L"[2] 胆汁瓶地面倒计时 %s"), MenuOnOff(g_optHazBileJar));
				rowColor = MenuToggleRgb(g_optHazBileJar);
				break;
			case HazardHudMenuAction::ToggleSpitter:
				swprintf_s(buf, 192, UiText(UiId::Text_fada26cd, L"[3] Spitter 酸液倒计时 %s"), MenuOnOff(g_optHazSpitter));
				rowColor = MenuToggleRgb(g_optHazSpitter);
				break;
			case HazardHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_026b97c8, L"[4] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
					g_hazHudScale, g_hazHudFont);
				rowColor = cAdjust;
				break;
			case HazardHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_a45cebb1, L"[5] 复位位置"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kHazardHudMenuItems[i].action == HazardHudMenuAction::ToggleSpitter) {
				y = SurfWrapDesign(y - 4, cMuted, UiText(UiId::Text_43628aae, L"    喷吐落地与 Spitter 死亡时生成的酸液都会计时"), MenuHintGap());
				y = SurfWrapDesign(y, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 12;
			}
		}
		footer();
	
}

// WAVE5

inline const wchar_t* FireGateHudSideLabel() {
	switch (g_fireGateHudSide) {
	case 1: return UiText(UiId::Text_f4055f32, L"上");
	case 2: return UiText(UiId::Text_7ed414c4, L"左");
	case 3: return UiText(UiId::Text_631946f8, L"右");
	default: return UiText(UiId::Text_ed1e6e73, L"下");
	}
}

enum class FireGateHudMenuAction : unsigned char {
	Toggle, CycleSize, ResetPosition, CycleSide, ToggleReload, ToggleFire,
};
struct FireGateHudMenuItem { FireGateHudMenuAction action; };
inline constexpr FireGateHudMenuItem kFireGateHudMenuItems[] = {
	{FireGateHudMenuAction::Toggle}, {FireGateHudMenuAction::CycleSize}, {FireGateHudMenuAction::ResetPosition},
	{FireGateHudMenuAction::CycleSide}, {FireGateHudMenuAction::ToggleReload}, {FireGateHudMenuAction::ToggleFire},
};
static_assert(_countof(kFireGateHudMenuItems) == 6 && _countof(kFireGateHudMenuItems) <= kMenuItemsPerPage,
	"fire gate HUD settings must stay within one numbered page");

int FireGateHudMenuPageCount();
bool FireGateHudMenuKey(int digit);

template <class Line, class Rule, class Footer>
void FireGateHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageFireGateHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_015d6812, L"换弹 / 开火后摇环  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_8983866a, L"换弹或较长开火间隔时出现在准星旁。紫环=换弹，青环=下次开火"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kFireGateHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kFireGateHudMenuItems[i].action) {
			case FireGateHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_e740f374, L"[1] 显示后摇环 %s"), MenuOnOff(g_optFireGateHud));
				rowColor = MenuToggleRgb(g_optFireGateHud);
				break;
			case FireGateHudMenuAction::CycleSize:
				swprintf_s(buf, 192, UiText(UiId::Text_aad393ab, L"[2] 半径 【%d】  也可按 - / = 调节"), g_fireGateHudSize);
				rowColor = cAdjust;
				break;
			case FireGateHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[3] 复位位置"), _TRUNCATE);
				break;
			case FireGateHudMenuAction::CycleSide:
				swprintf_s(buf, 192, UiText(UiId::Text_2283d23c, L"[4] 环位置 【%s】  下→上→左→右"), FireGateHudSideLabel());
				rowColor = RGB(180, 220, 255);
				break;
			case FireGateHudMenuAction::ToggleReload:
				swprintf_s(buf, 192, UiText(UiId::FireGateReloadToggle, L"[5] 换弹进度 %s"), MenuOnOff(g_fireGateHudReload));
				rowColor = MenuToggleRgb(g_fireGateHudReload);
				break;
			case FireGateHudMenuAction::ToggleFire:
				swprintf_s(buf, 192, UiText(UiId::FireGateFireToggle, L"[6] 开火后摇 %s"), MenuOnOff(g_fireGateHudFire));
				rowColor = MenuToggleRgb(g_fireGateHudFire);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kFireGateHudMenuItems[i].action == FireGateHudMenuAction::Toggle) {
				y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
				line(y, RGB(180, 220, 255), UiText(UiId::Text_16ad7ace, L"    方向键挪环心相对准星的偏移（按住连移，Shift 大步）"));
				y += lh + 12;
			}
		}
		footer();
	
}

