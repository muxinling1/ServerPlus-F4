#pragma once
#include "hud/satellite/skeeto_notice_hud_externs.h"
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

inline constexpr PosScaleHudMenuItem kFinaleHudMenuItems[] = {
	{PosScaleHudMenuAction::Toggle}, {PosScaleHudMenuAction::AdjustScale}, {PosScaleHudMenuAction::ResetPosition},
};
static_assert(_countof(kFinaleHudMenuItems) == 3 && _countof(kFinaleHudMenuItems) <= kMenuItemsPerPage,
	"finale rescue HUD settings must stay within one numbered page");

void FinaleHudResetPos();
void ClampFinaleHud();
void FinaleHudInvalidateFont();
void FinaleRescueHudClear();

int FinaleHudMenuPageCount();

template <class Line, class Rule, class Footer>
void FinaleHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageFinaleHud) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_ad2a7118, L"终局救援阶段 HUD  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_f66a5bc2, L"终局阶段计时与已发生的坦克事件，平时不显示；不预测下一波"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kFinaleHudMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kFinaleHudMenuItems[i].action) {
		case PosScaleHudMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_9a5fc7f1, L"[1] 显示终局救援阶段 HUD %s"), MenuOnOff(g_optFinaleRescueHud));
			rowColor = MenuToggleRgb(g_optFinaleRescueHud);
			break;
		case PosScaleHudMenuAction::AdjustScale:
			swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
				g_finaleHudScale, g_finaleHudFont);
			rowColor = cAdjust;
			break;
		case PosScaleHudMenuAction::ResetPosition:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_92ad7249, L"[3] 复位位置（上中）"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 4;
		if (kFinaleHudMenuItems[i].action == PosScaleHudMenuAction::Toggle) {
			y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_071c202e, L"    关闭后须关闭菜单，该项才会从画面消失"), MenuHintGap());
			line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += lh + 12;
		}
	}
	footer();
}

bool FinaleHudMenuKey(int digit);
bool FinaleHudMenuAdjust(int dir);

// WAVE4
enum class DirectorHudMenuAction : unsigned char { Toggle, ResetPosition };
struct DirectorHudMenuItem { DirectorHudMenuAction action; };
inline constexpr DirectorHudMenuItem kDirectorHudMenuItems[] = {
	{DirectorHudMenuAction::Toggle}, {DirectorHudMenuAction::ResetPosition},
};
static_assert(_countof(kDirectorHudMenuItems) == 2 && _countof(kDirectorHudMenuItems) <= kMenuItemsPerPage,
	"director HUD settings must stay within one numbered page");

enum class DirectorPhaseHudMenuAction : unsigned char {
	Toggle, CycleMode, AdjustScale, CycleFont, ResetPosition,
};
struct DirectorPhaseHudMenuItem { DirectorPhaseHudMenuAction action; };
inline constexpr DirectorPhaseHudMenuItem kDirectorPhaseHudMenuItems[] = {
	{DirectorPhaseHudMenuAction::Toggle}, {DirectorPhaseHudMenuAction::CycleMode},
	{DirectorPhaseHudMenuAction::AdjustScale}, {DirectorPhaseHudMenuAction::CycleFont},
	{DirectorPhaseHudMenuAction::ResetPosition},
};
static_assert(_countof(kDirectorPhaseHudMenuItems) == 5 && _countof(kDirectorPhaseHudMenuItems) <= kMenuItemsPerPage,
	"director phase HUD settings must stay within one numbered page");

enum class WitchStartleHudMenuAction : unsigned char { Toggle, AdjustScale, CycleFont, ResetPosition };
struct WitchStartleHudMenuItem { WitchStartleHudMenuAction action; };
inline constexpr WitchStartleHudMenuItem kWitchStartleHudMenuItems[] = {
	{WitchStartleHudMenuAction::Toggle}, {WitchStartleHudMenuAction::AdjustScale},
	{WitchStartleHudMenuAction::CycleFont}, {WitchStartleHudMenuAction::ResetPosition},
};
static_assert(_countof(kWitchStartleHudMenuItems) == 4 && _countof(kWitchStartleHudMenuItems) <= kMenuItemsPerPage,
	"witch startle HUD settings must stay within one numbered page");

enum class TankSpawnNoticeMenuAction : unsigned char {
	ToggleTank, ToggleHorde, AdjustScale, CycleFont, ResetPosition,
};
struct TankSpawnNoticeMenuItem { TankSpawnNoticeMenuAction action; };
inline constexpr TankSpawnNoticeMenuItem kTankSpawnNoticeMenuItems[] = {
	{TankSpawnNoticeMenuAction::ToggleTank}, {TankSpawnNoticeMenuAction::ToggleHorde},
	{TankSpawnNoticeMenuAction::AdjustScale}, {TankSpawnNoticeMenuAction::CycleFont},
	{TankSpawnNoticeMenuAction::ResetPosition},
};
static_assert(_countof(kTankSpawnNoticeMenuItems) == 5 && _countof(kTankSpawnNoticeMenuItems) <= kMenuItemsPerPage,
	"tank spawn notice settings must stay within one numbered page");

enum class TankRockNoticeMenuAction : unsigned char {
	Toggle, CycleDuration, AdjustScale, CycleFont, ResetPosition,
};
struct TankRockNoticeMenuItem { TankRockNoticeMenuAction action; };
inline constexpr TankRockNoticeMenuItem kTankRockNoticeMenuItems[] = {
	{TankRockNoticeMenuAction::Toggle}, {TankRockNoticeMenuAction::CycleDuration},
	{TankRockNoticeMenuAction::AdjustScale}, {TankRockNoticeMenuAction::CycleFont},
	{TankRockNoticeMenuAction::ResetPosition},
};
static_assert(_countof(kTankRockNoticeMenuItems) == 5 && _countof(kTankRockNoticeMenuItems) <= kMenuItemsPerPage,
	"tank rock notice settings must stay within one numbered page");

enum class SiPresenceHudMenuAction : unsigned char { ToggleTotal, ToggleSmoker, AdjustScale, ResetPosition, ToggleCommon };
struct SiPresenceHudMenuItem { SiPresenceHudMenuAction action; };
inline constexpr SiPresenceHudMenuItem kSiPresenceHudMenuItems[] = {
	{SiPresenceHudMenuAction::ToggleTotal}, {SiPresenceHudMenuAction::ToggleSmoker},
	{SiPresenceHudMenuAction::AdjustScale}, {SiPresenceHudMenuAction::ResetPosition},
	{SiPresenceHudMenuAction::ToggleCommon},
};
static_assert(_countof(kSiPresenceHudMenuItems) == 5 && _countof(kSiPresenceHudMenuItems) <= kMenuItemsPerPage,
	"SI presence HUD settings must stay within one numbered page");

enum class TankTargetHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct TankTargetHudMenuItem { TankTargetHudMenuAction action; };
inline constexpr TankTargetHudMenuItem kTankTargetHudMenuItems[] = {
	{TankTargetHudMenuAction::Toggle}, {TankTargetHudMenuAction::AdjustScale}, {TankTargetHudMenuAction::ResetPosition},
};
static_assert(_countof(kTankTargetHudMenuItems) == 3 && _countof(kTankTargetHudMenuItems) <= kMenuItemsPerPage,
	"tank target HUD settings must stay within one numbered page");

enum class DamageSourceHudMenuAction : unsigned char { Toggle, CycleMode, AdjustScale, ResetPosition };
struct DamageSourceHudMenuItem { DamageSourceHudMenuAction action; };
inline constexpr DamageSourceHudMenuItem kDamageSourceHudMenuItems[] = {
	{DamageSourceHudMenuAction::Toggle}, {DamageSourceHudMenuAction::CycleMode},
	{DamageSourceHudMenuAction::AdjustScale}, {DamageSourceHudMenuAction::ResetPosition},
};
static_assert(_countof(kDamageSourceHudMenuItems) == 4 && _countof(kDamageSourceHudMenuItems) <= kMenuItemsPerPage,
	"damage source HUD settings must stay within one numbered page");

enum class FriendlyFireHudMenuAction : unsigned char { Toggle, Scope, ReverseCompat, AdjustScale, ResetPosition };
struct FriendlyFireHudMenuItem { FriendlyFireHudMenuAction action; };
inline constexpr FriendlyFireHudMenuItem kFriendlyFireHudMenuItems[] = {
	{FriendlyFireHudMenuAction::Toggle}, {FriendlyFireHudMenuAction::Scope},
	{FriendlyFireHudMenuAction::ReverseCompat}, {FriendlyFireHudMenuAction::AdjustScale},
	{FriendlyFireHudMenuAction::ResetPosition},
};
static_assert(_countof(kFriendlyFireHudMenuItems) == 5 && _countof(kFriendlyFireHudMenuItems) <= kMenuItemsPerPage,
	"friendly fire HUD settings must stay within one numbered page");

enum class SiAggroHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct SiAggroHudMenuItem { SiAggroHudMenuAction action; };
inline constexpr SiAggroHudMenuItem kSiAggroHudMenuItems[] = {
	{SiAggroHudMenuAction::Toggle}, {SiAggroHudMenuAction::AdjustScale}, {SiAggroHudMenuAction::ResetPosition},
};
static_assert(_countof(kSiAggroHudMenuItems) == 3 && _countof(kSiAggroHudMenuItems) <= kMenuItemsPerPage,
	"SI aggro HUD settings must stay within one numbered page");

enum class WitchRageHudMenuAction : unsigned char { Toggle, ToggleWander, AdjustScale, ResetPosition };
struct WitchRageHudMenuItem { WitchRageHudMenuAction action; };
inline constexpr WitchRageHudMenuItem kWitchRageHudMenuItems[] = {
	{WitchRageHudMenuAction::Toggle}, {WitchRageHudMenuAction::ToggleWander},
	{WitchRageHudMenuAction::AdjustScale}, {WitchRageHudMenuAction::ResetPosition},
};
static_assert(_countof(kWitchRageHudMenuItems) == 4 && _countof(kWitchRageHudMenuItems) <= kMenuItemsPerPage,
	"witch rage HUD settings must stay within one numbered page");

enum class BossDmgBoardHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct BossDmgBoardHudMenuItem { BossDmgBoardHudMenuAction action; };
inline constexpr BossDmgBoardHudMenuItem kBossDmgBoardHudMenuItems[] = {
	{BossDmgBoardHudMenuAction::Toggle}, {BossDmgBoardHudMenuAction::AdjustScale},
	{BossDmgBoardHudMenuAction::ResetPosition},
};
static_assert(_countof(kBossDmgBoardHudMenuItems) == 3 && _countof(kBossDmgBoardHudMenuItems) <= kMenuItemsPerPage,
	"boss damage board HUD settings must stay within one numbered page");

enum class IgniteHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct IgniteHudMenuItem { IgniteHudMenuAction action; };
inline constexpr IgniteHudMenuItem kIgniteHudMenuItems[] = {
	{IgniteHudMenuAction::Toggle}, {IgniteHudMenuAction::AdjustScale}, {IgniteHudMenuAction::ResetPosition},
};
static_assert(_countof(kIgniteHudMenuItems) == 3 && _countof(kIgniteHudMenuItems) <= kMenuItemsPerPage,
	"ignite HUD settings must stay within one numbered page");

enum class WitchHpHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct WitchHpHudMenuItem { WitchHpHudMenuAction action; };
inline constexpr WitchHpHudMenuItem kWitchHpHudMenuItems[] = {
	{WitchHpHudMenuAction::Toggle}, {WitchHpHudMenuAction::AdjustScale}, {WitchHpHudMenuAction::ResetPosition},
};
static_assert(_countof(kWitchHpHudMenuItems) == 3 && _countof(kWitchHpHudMenuItems) <= kMenuItemsPerPage,
	"witch HP HUD settings must stay within one numbered page");

int DirectorHudMenuPageCount();
int DirectorPhaseHudMenuPageCount();
int WitchStartleHudMenuPageCount();
int TankSpawnNoticeMenuPageCount();
int TankRockNoticeMenuPageCount();
int SiPresenceHudMenuPageCount();
int TankTargetHudMenuPageCount();
int DamageSourceHudMenuPageCount();
int FriendlyFireHudMenuPageCount();
int SiAggroHudMenuPageCount();
int WitchRageHudMenuPageCount();
int BossDmgBoardHudMenuPageCount();
int IgniteHudMenuPageCount();
int WitchHpHudMenuPageCount();
bool WorldNoticeHudMenuKey(int digit);
bool WorldNoticeHudMenuAdjust(int dir);

template <class Line, class Rule, class Footer>
void DirectorHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageDirectorHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_1cd2b4f4, L"导演压力 HUD  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_d7d6edab, L"按玩家槽画压力柱。阶段名读取与原版导演 HUD 相同的导演节奏，不用压力值猜测"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kDirectorHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kDirectorHudMenuItems[i].action) {
			case DirectorHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_363934ad, L"[1] 显示导演压力 HUD %s"), MenuOnOff(g_optCustomDirectorHud));
				rowColor = MenuToggleRgb(g_optCustomDirectorHud);
				break;
			case DirectorHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_f7cd8255, L"[2] 复位位置"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kDirectorHudMenuItems[i].action == DirectorHudMenuAction::Toggle) {
				y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_200846ae, L"    关掉后须关闭菜单，该项才会从画面消失"), MenuHintGap());
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 4;
				y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_a0a1923a, L"    战斗增强与视听优化里的「原版导演HUD」是另一套，互不影响"), MenuHintGap());
				swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
					g_dirHudScale, g_dirHudFont);
				line(y, cAdjust, buf);
				y += lh + 12;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void DirectorPhaseHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageDirectorPhaseHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_762c3409, L"简洁版导演 HUD  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::Text_fc21c446, L"阶段名与原版导演 HUD 相同（BUILD_UP / SUSTAIN_PEAK / PEAK_FADE / RELAX），读不到则不显示。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kDirectorPhaseHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kDirectorPhaseHudMenuItems[i].action) {
			case DirectorPhaseHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_acce3606, L"[1] 显示简洁版导演 HUD %s"), MenuOnOff(g_optDirectorPhaseHud));
				rowColor = MenuToggleRgb(g_optDirectorPhaseHud);
				break;
			case DirectorPhaseHudMenuAction::CycleMode:
				swprintf_s(buf, 192, UiText(UiId::Text_450a3afe, L"[2] 显示模式 【%s】"),
					g_dirPhaseHudMode == 2 ? UiText(UiId::Text_743ad478, L"2 常驻显示") : UiText(UiId::Text_4563d3db, L"1 转阶段后 5 秒"));
				rowColor = RGB(180, 220, 255);
				break;
			case DirectorPhaseHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_164c26c2, L"[3] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
					g_dirPhaseHudScale, g_dirPhaseHudFont);
				rowColor = cAdjust;
				break;
			case DirectorPhaseHudMenuAction::CycleFont:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_10c14e0c, L"[4] 字号 +2（循环）"), _TRUNCATE);
				break;
			case DirectorPhaseHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_97117c07, L"[5] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kDirectorPhaseHudMenuItems[i].action == DirectorPhaseHudMenuAction::AdjustScale) {
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 4;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void WitchStartleHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageWitchStartleHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_1f21b694, L"惊扰女巫提示 HUD  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf); rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::Text_8ec7c228, L"直接监听 witch_harasser_set，只提示首次惊扰。显示玩家名或人机角色名，不用 userid。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kWitchStartleHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kWitchStartleHudMenuItems[i].action) {
			case WitchStartleHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_30d643ce, L"[1] 显示惊扰女巫提示 HUD %s"), MenuOnOff(g_optWitchStartleHud));
				rowColor = MenuToggleRgb(g_optWitchStartleHud);
				break;
			case WitchStartleHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_9b0dc29a, L"[2] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
					g_witchStartleHudScale, g_witchStartleHudFont);
				rowColor = cAdjust;
				break;
			case WitchStartleHudMenuAction::CycleFont:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_de91b2a4, L"[3] 字号 +2（循环）"), _TRUNCATE);
				break;
			case WitchStartleHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_96a4811a, L"[4] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kWitchStartleHudMenuItems[i].action == WitchStartleHudMenuAction::AdjustScale) {
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 4;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void TankSpawnNoticeMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageTankSpawnNotice) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_20479293, L"坦克 / 尸潮出现提示  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_ae84a3c5, L"直接监听 tank_spawn / create_panic_event，不轮询实体"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kTankSpawnNoticeMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kTankSpawnNoticeMenuItems[i].action) {
			case TankSpawnNoticeMenuAction::ToggleTank:
				swprintf_s(buf, 192, UiText(UiId::Text_bd20609b, L"[1] 显示坦克出现提示 %s"), MenuOnOff(TankNoticeTankEnabled()));
				rowColor = MenuToggleRgb(TankNoticeTankEnabled());
				break;
			case TankSpawnNoticeMenuAction::ToggleHorde:
				swprintf_s(buf, 192, UiText(UiId::Text_75c000da, L"[2] 显示尸潮出现提示 %s"), MenuOnOff(TankNoticeHordeEnabled()));
				rowColor = MenuToggleRgb(TankNoticeHordeEnabled());
				break;
			case TankSpawnNoticeMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_164c26c2, L"[3] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
					TankNoticeMenuState().scale, TankNoticeMenuState().font);
				rowColor = cAdjust;
				break;
			case TankSpawnNoticeMenuAction::CycleFont:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_10c14e0c, L"[4] 字号 +2（循环）"), _TRUNCATE);
				break;
			case TankSpawnNoticeMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_97117c07, L"[5] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kTankSpawnNoticeMenuItems[i].action == TankSpawnNoticeMenuAction::ToggleHorde) {
				y = SurfWrapDesign(y - 4, cHudOff, UiText(UiId::Text_1d6fd5c2, L"    仅 Director/Panic Event；不包含胆汁吸引等所有尸潮"), MenuHintGap());
			} else if (kTankSpawnNoticeMenuItems[i].action == TankSpawnNoticeMenuAction::AdjustScale) {
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 4;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void TankRockNoticeMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageTankRockNotice) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_3494d809, L"Tank 举石预警 HUD  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::Text_ab389b32, L"举石起手出凭证条；多 Tank 各一条。低抛为 E砖，单手快丢为 右键砖，双手慢丢为 R砖。"), MenuHintGap());
		y = SurfWrapDesign(y, cMuted,
			UiText(UiId::Text_28bf42c7, L"砸中按扔者灭；不扫石头实体。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kTankRockNoticeMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kTankRockNoticeMenuItems[i].action) {
			case TankRockNoticeMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::Text_de549a32, L"[1] 显示 Tank 举石预警 %s"), MenuOnOff(g_optTankRockNotice));
				rowColor = MenuToggleRgb(g_optTankRockNotice);
				break;
			case TankRockNoticeMenuAction::CycleDuration:
				swprintf_s(buf, 192, UiText(UiId::Text_24c6e28a, L"[2] 显示时长 【%d ms】"), g_tankRockNoticeMs);
				rowColor = RGB(180, 220, 255);
				break;
			case TankRockNoticeMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_164c26c2, L"[3] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift/Ctrl+`-`/`=`"),
					g_tankRockNoticeHudScale, g_tankRockNoticeHudFont);
				rowColor = cAdjust;
				break;
			case TankRockNoticeMenuAction::CycleFont:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_10c14e0c, L"[4] 字号 +2（循环）"), _TRUNCATE);
				break;
			case TankRockNoticeMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_97117c07, L"[5] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
			if (kTankRockNoticeMenuItems[i].action == TankRockNoticeMenuAction::AdjustScale) {
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 4;
			}
		}
		footer();
	
}

enum class BossPresenceAction { Tank, Witch, Scale, Reset };
struct BossPresenceMenuItem { UiId id; const wchar_t* text; BossPresenceAction action; };
inline constexpr BossPresenceMenuItem kBossPresenceMenuItems[] = {
	{UiId::BossPresenceTank, L"[1] 显示 Tank 数量 %s", BossPresenceAction::Tank},
	{UiId::BossPresenceWitch, L"[2] 显示 Witch 数量 %s", BossPresenceAction::Witch},
	{UiId::Text_97b80292, L"[3] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift+`-`/`=`", BossPresenceAction::Scale},
	{UiId::Text_96a4811a, L"[4] 复位位置（上中）", BossPresenceAction::Reset},
};
static_assert(_countof(kBossPresenceMenuItems) <= kMenuItemsPerPage);

template <class Line, class Rule, class Footer>
void BossPresenceHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF title, COLORREF hint, COLORREF adjust) {
	const auto& boss = g_bossPresence;
	wchar_t buf[192]{};
	line(10, title, UiText(UiId::BossPresenceName, L"Tank / Witch 数量 HUD"));
	rule();
	int y = SurfWrapDesign(48, hint, UiText(UiId::BossPresenceHint, L"灰色表示零只，单只亮色，多只加深警示。Witch 只统计客户端已同步的存活个体，远处可能漏计。"), MenuHintGap());
	const int step = MenuDesignLineH() + 10;
	int digit = 0;
	for (const auto& item : kBossPresenceMenuItems) {
		const auto text = UiText(item.id, item.text);
		COLORREF color = adjust;
		if (item.action == BossPresenceAction::Scale)
			swprintf_s(buf, text, boss.scale, boss.font);
		else if (item.action == BossPresenceAction::Reset)
			wcsncpy_s(buf, text, _TRUNCATE);
		else {
			const bool enabled = item.action == BossPresenceAction::Tank ? boss.tank : boss.witch;
			swprintf_s(buf, text, MenuOnOff(enabled));
			color = MenuToggleRgb(enabled);
		}
		MenuRenumberItem(buf, _countof(buf), ++digit);
		line(y, color, buf);
		y += step;
		if (item.action == BossPresenceAction::Scale) {
			line(y, hint, UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
			y += step;
		}
	}
	footer();
}

template <class Line, class Rule, class Footer>
void SiPresenceHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageSiPresenceHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, UiText(UiId::Text_0dfdd98a, L"在场特感与普感数量 HUD  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_5bcb188a, L"特感总数只统计六种已生成且存活的普通特感，不含 Tank 和灵魂状态的特感。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kSiPresenceHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kSiPresenceHudMenuItems[i].action) {
			case SiPresenceHudMenuAction::ToggleTotal:
				swprintf_s(buf, 192, UiText(UiId::Text_3fc5a8a7, L"[1] 显示普通特感总数 %s"), MenuOnOff(g_optSiPresenceTotal));
				rowColor = MenuToggleRgb(g_optSiPresenceTotal);
				break;
			case SiPresenceHudMenuAction::ToggleSmoker:
				swprintf_s(buf, 192, UiText(UiId::Text_3ad1c6c1, L"[2] 显示在场 Smoker 数量 %s"), MenuOnOff(g_optSiPresenceSmoker));
				rowColor = MenuToggleRgb(g_optSiPresenceSmoker);
				break;
			case SiPresenceHudMenuAction::ToggleCommon:
				swprintf_s(buf, 192, UiText(UiId::SiPresenceToggleCommon, L"[5] 显示普感数量 %s"), MenuOnOff(g_optSiPresenceCommon));
				rowColor = MenuToggleRgb(g_optSiPresenceCommon);
				break;
			case SiPresenceHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::Text_97b80292, L"[3] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift+`-`/`=`"),
					g_siPresenceHudScale, g_siPresenceHudFont);
				rowColor = cAdjust;
				break;
			case SiPresenceHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_96a4811a, L"[4] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + (digit <= 2 ? 8 : 12);
			if (kSiPresenceHudMenuItems[i].action == SiPresenceHudMenuAction::AdjustScale) {
				line(y, RGB(180, 220, 255), UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"));
				y += lh + 12;
			} else if (kSiPresenceHudMenuItems[i].action == SiPresenceHudMenuAction::ResetPosition) {
				y = SurfWrapDesign(y, cMuted, UiText(UiId::Text_2d77327e, L"    本地服统计全图存活普感；专服只统计客户端同步到的普感。"), MenuHintGap());
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void TankTargetHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageTankTargetHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::TankTargetHudTitle, L"Tank 当前仇恨目标 HUD"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::TankTargetHudPageHint,
			L"已实机确认：这是 Tank 当前仇恨目标。目标为自己时显示红色提醒。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kTankTargetHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kTankTargetHudMenuItems[i].action) {
			case TankTargetHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::TankTargetHudEnabled, L"[1] 显示 Tank 仇恨目标 HUD %s"), MenuOnOff(g_optTankTargetHud));
				rowColor = MenuToggleRgb(g_optTankTargetHud);
				break;
			case TankTargetHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::TankTargetHudSize, L"[2] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					g_tankTargetHudScale, g_tankTargetHudFont);
				rowColor = cAdjust;
				break;
			case TankTargetHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::TankTargetHudReset, L"[3] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 8;
			if (kTankTargetHudMenuItems[i].action == TankTargetHudMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::TankTargetHudPositionHint,
					L"方向键挪位置，Shift 大步；仅在开启后每 250ms 检查一次客户端玩家槽。"));
				y += lh + 8;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void DamageSourceHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageDamageSourceHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::DamageSourceHudTitle, L"伤害来源 HUD"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::DamageSourceHudPageHint,
			L"使用客户端收到的 player_hurt_concise；按伤害事件显示攻击者与扣血量。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kDamageSourceHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kDamageSourceHudMenuItems[i].action) {
			case DamageSourceHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::DamageSourceHudEnabled, L"[1] 显示伤害来源 HUD %s"), MenuOnOff(g_optDamageSourceHud));
				rowColor = MenuToggleRgb(g_optDamageSourceHud);
				break;
			case DamageSourceHudMenuAction::CycleMode:
				swprintf_s(buf, 192, UiText(UiId::DamageSourceHudMode, L"[2] 来源范围 【%s】"),
					UiText(g_damageSourceHudMode == 0 ? UiId::DamageSourceHudTeammates : UiId::DamageSourceHudAll,
						g_damageSourceHudMode == 0 ? L"仅队友" : L"全部来源"));
				break;
			case DamageSourceHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::DamageSourceHudSize, L"[3] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					g_damageSourceHudScale, g_damageSourceHudFont);
				rowColor = cAdjust;
				break;
			case DamageSourceHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::DamageSourceHudReset, L"[4] 复位位置（右上）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 8;
			if (kDamageSourceHudMenuItems[i].action == DamageSourceHudMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::DamageSourceHudPositionHint,
					L"方向键全屏挪位置，Shift 大步移动。"));
				y += lh + 8;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void FriendlyFireHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageFriendlyFireHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::FriendlyFireHudTitle, L"黑枪伤害提示 HUD"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::FriendlyFireHudPageHint,
			L"全队模式也显示队友之间的误伤。自己受到的伤害只在伤害来源 HUD 中显示。反伤服兼容只识别最常见的「队友假 1 血 + 开枪者自伤」实现。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kFriendlyFireHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kFriendlyFireHudMenuItems[i].action) {
			case FriendlyFireHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::FriendlyFireHudEnabled, L"[1] 黑枪伤害提示 HUD %s"), MenuOnOff(g_optFriendlyFireHud));
				rowColor = MenuToggleRgb(g_optFriendlyFireHud);
				break;
			case FriendlyFireHudMenuAction::Scope:
				swprintf_s(buf, 192, UiText(UiId::FriendlyFireHudScope, L"[2] 显示范围 【%s】"),
					g_friendlyFireHudAll ? UiText(UiId::FriendlyFireHudAll, L"全队") : UiText(UiId::FriendlyFireHudOwn, L"仅自己造成"));
				break;
			case FriendlyFireHudMenuAction::ReverseCompat:
				swprintf_s(buf, 192, UiText(UiId::FriendlyFireHudReverseCompat, L"[3] 反伤服兼容 %s"),
					MenuOnOff(g_optFriendlyFireReverseCompat));
				rowColor = MenuToggleRgb(g_optFriendlyFireReverseCompat);
				break;
			case FriendlyFireHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::FriendlyFireHudSize, L"[4] 整体 【%d%%】  `-`/`+`"), g_friendlyFireHudScale);
				rowColor = cAdjust;
				break;
			case FriendlyFireHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::FriendlyFireHudReset, L"[5] 复位位置（右上）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 8;
			if (kFriendlyFireHudMenuItems[i].action == FriendlyFireHudMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::FriendlyFireHudPositionHint,
					L"方向键移动这个面板，按住 Shift 加速。"));
				y += lh + 8;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void SiAggroHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageSiAggroHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::SiAggroHudEntryName, L"特感仇恨显示"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::SiAggroHudPageHint,
			L"列出仇恨指向自己的特感（不含 Tank），读取与 Tank 仇恨目标相同的客户端字段。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kSiAggroHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kSiAggroHudMenuItems[i].action) {
			case SiAggroHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::SiAggroHudEnabled, L"[1] 显示特感仇恨显示 %s"), MenuOnOff(g_optSiAggroHud));
				rowColor = MenuToggleRgb(g_optSiAggroHud);
				break;
			case SiAggroHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::SiAggroHudSize, L"[2] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					g_siAggroHudScale, g_siAggroHudFont);
				rowColor = cAdjust;
				break;
			case SiAggroHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::SiAggroHudReset, L"[3] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 8;
			if (kSiAggroHudMenuItems[i].action == SiAggroHudMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::SiAggroHudPositionHint,
					L"方向键挪位置，Shift 大步；仅在开启后每 250ms 检查一次客户端玩家槽。"));
				y += lh + 8;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void WitchRageHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageWitchRageHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::WitchRageHudEntryName, L"坐妹惊扰度 HUD"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::WitchRageHudPageHint,
			L"粗条为坐妹惊扰度，蓝色细条为游荡怒气；数值大于 0 或在变化时显示。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kWitchRageHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kWitchRageHudMenuItems[i].action) {
			case WitchRageHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::WitchRageHudEnabled, L"[1] 显示坐妹惊扰度 HUD %s"), MenuOnOff(g_optWitchRageHud));
				rowColor = MenuToggleRgb(g_optWitchRageHud);
				break;
			case WitchRageHudMenuAction::ToggleWander:
				swprintf_s(buf, 192, UiText(UiId::WitchRageHudWander, L"[2] 游荡怒气细条 %s"), MenuOnOff(g_witchRageHudWander));
				rowColor = MenuToggleRgb(g_witchRageHudWander);
				break;
			case WitchRageHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::WitchRageHudSize, L"[3] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					g_witchRageHudScale, g_witchRageHudFont);
				rowColor = cAdjust;
				break;
			case WitchRageHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::WitchRageHudReset, L"[4] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 8;
			if (kWitchRageHudMenuItems[i].action == WitchRageHudMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::WitchRageHudPositionHint,
					L"方向键挪位置，Shift 大步；开启后每 250ms 更新 Witch 怒气信息。"));
				y += lh + 8;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void BossDmgBoardHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageBossDmgBoardHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::BossDmgBoardEntryName, L"Boss 伤害排行 HUD"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::BossDmgBoardPageHint,
			L"伤害为检查点 Tank / Witch 伤害累计值相对上次 Boss 击杀或回合开始的增量。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kBossDmgBoardHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kBossDmgBoardHudMenuItems[i].action) {
			case BossDmgBoardHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::BossDmgBoardEnabled, L"[1] 显示 Boss 伤害排行 HUD %s"), MenuOnOff(g_optBossDmgBoardHud));
				rowColor = MenuToggleRgb(g_optBossDmgBoardHud);
				break;
			case BossDmgBoardHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::BossDmgBoardSize, L"[2] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					g_bossDmgBoardHudScale, g_bossDmgBoardHudFont);
				rowColor = cAdjust;
				break;
			case BossDmgBoardHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::BossDmgBoardReset, L"[3] 复位位置（右上）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 8;
			if (kBossDmgBoardHudMenuItems[i].action == BossDmgBoardHudMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::BossDmgBoardPositionHint,
					L"方向键挪位置，Shift 大步；只在 Tank / Witch 死亡时读取生还者伤害累计。"));
				y += lh + 8;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void IgniteHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageIgniteHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::IgniteHudEntryName, L"Boss 点燃提示 HUD"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::IgniteHudPageHint,
			L"使用 zombie_ignited 事件，受害者为 Witch 或 Tank 时提示约 3 秒。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kIgniteHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kIgniteHudMenuItems[i].action) {
			case IgniteHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::IgniteHudEnabled, L"[1] 显示 Boss 点燃提示 HUD %s"), MenuOnOff(g_optIgniteHud));
				rowColor = MenuToggleRgb(g_optIgniteHud);
				break;
			case IgniteHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::IgniteHudSize, L"[2] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					g_igniteHudScale, g_igniteHudFont);
				rowColor = cAdjust;
				break;
			case IgniteHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::IgniteHudReset, L"[3] 复位位置（上中）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 8;
			if (kIgniteHudMenuItems[i].action == IgniteHudMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::IgniteHudPositionHint,
					L"方向键挪位置，Shift 大步移动。"));
				y += lh + 8;
			}
		}
		footer();
	
}

template <class Line, class Rule, class Footer>
void WitchHpHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageWitchHpHud) return;
	wchar_t buf[192]{};
		swprintf_s(buf, 192, L"%s  v%s", UiText(UiId::WitchHpHudEntryName, L"Witch 血量 HUD"), SKEETO_VERSION_W);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::WitchHpHudPageHint,
			L"屏幕 HUD，不跟随 Witch 模型。客户端无 Witch 实体血量，用检查点伤害累计估算；受伤时显示。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kWitchHpHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kWitchHpHudMenuItems[i].action) {
			case WitchHpHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::WitchHpHudEnabled, L"[1] 显示 Witch 血量 HUD %s"), MenuOnOff(g_optWitchHpHud));
				rowColor = MenuToggleRgb(g_optWitchHpHud);
				break;
			case WitchHpHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::WitchHpHudSize, L"[2] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					g_witchHpHudScale, g_witchHpHudFont);
				rowColor = cAdjust;
				break;
			case WitchHpHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::WitchHpHudReset, L"[3] 复位位置"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 8;
			if (kWitchHpHudMenuItems[i].action == WitchHpHudMenuAction::ResetPosition) {
				line(y, RGB(180, 220, 255), UiText(UiId::WitchHpHudPositionHint,
					L"方向键挪位置，Shift 大步；开启后每 250ms 读取生还者对 Witch 的检查点伤害累计。"));
				y += lh + 8;
			}
		}
		footer();
	
}

