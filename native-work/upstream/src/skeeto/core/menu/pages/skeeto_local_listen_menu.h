#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

#include "settings/skeeto_listen_local_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "settings/skeeto_clientux_settings.h"
#include "menu/pages/skeeto_local_listen_menu_externs.h"
#include "bus/skeeto_hub_menu_externs.h"
enum class LocalCharacterHubMenuAction : unsigned char { ToggleCharChange, OpenPick };
struct LocalCharacterHubMenuItem { LocalCharacterHubMenuAction action; };
inline constexpr LocalCharacterHubMenuItem kLocalCharacterHubMenuItems[] = {
	{LocalCharacterHubMenuAction::ToggleCharChange}, {LocalCharacterHubMenuAction::OpenPick},
};
static_assert(_countof(kLocalCharacterHubMenuItems) == 2 && _countof(kLocalCharacterHubMenuItems) <= kMenuItemsPerPage,
	"local character hub settings must stay within one numbered page");

enum class ColorCorrectionMenuAction : unsigned char { ToggleAll, ToggleEntities };
struct ColorCorrectionMenuItem { ColorCorrectionMenuAction action; };
inline constexpr ColorCorrectionMenuItem kColorCorrectionMenuItems[] = {
	{ColorCorrectionMenuAction::ToggleAll}, {ColorCorrectionMenuAction::ToggleEntities},
};
static_assert(_countof(kColorCorrectionMenuItems) == 2 && _countof(kColorCorrectionMenuItems) <= kMenuItemsPerPage,
	"color correction settings must stay within one numbered page");

enum class DspLockMenuAction : unsigned char { ToggleLock, ToggleOff };
struct DspLockMenuItem { DspLockMenuAction action; };
inline constexpr DspLockMenuItem kDspLockMenuItems[] = {
	{DspLockMenuAction::ToggleLock}, {DspLockMenuAction::ToggleOff},
};
static_assert(_countof(kDspLockMenuItems) == 2 && _countof(kDspLockMenuItems) <= kMenuItemsPerPage,
	"dsp lock settings must stay within one numbered page");

enum class GunFeelMenuAction : unsigned char { ToggleEnabled, CyclePreset, AdjustGain };
struct GunFeelMenuItem { GunFeelMenuAction action; };
inline constexpr GunFeelMenuItem kGunFeelMenuItems[] = {
	{GunFeelMenuAction::ToggleEnabled}, {GunFeelMenuAction::CyclePreset}, {GunFeelMenuAction::AdjustGain},
};
static_assert(_countof(kGunFeelMenuItems) == 3 && _countof(kGunFeelMenuItems) <= kMenuItemsPerPage,
	"gun feel settings must stay within one numbered page");

enum class InfectedHpMenuAction : unsigned char { Toggle, ToggleCompact };
struct InfectedHpMenuItem { InfectedHpMenuAction action; };
inline constexpr InfectedHpMenuItem kInfectedHpMenuItems[] = {
	{InfectedHpMenuAction::Toggle}, {InfectedHpMenuAction::ToggleCompact},
};
static_assert(_countof(kInfectedHpMenuItems) == 2 && _countof(kInfectedHpMenuItems) <= kMenuItemsPerPage,
	"infected HP settings must stay within one numbered page");

enum class LocalDebugMenuAction : unsigned char {
	ToggleNoise,
	ToggleSpawnAreas,
	ToggleHitboxes,
	ToggleFootsteps,
	ToggleInferno,
	ToggleChainsaw,
	ToggleMeleeSwing,
	ToggleShowSwings,
	ToggleExplosiveRadius,
	ToggleTongue,
	ToggleTankRock,
	ToggleVomit,
};
struct LocalDebugMenuItem {
	UiId labelId;
	const wchar_t* label;
	UiId disabledLabelId;
	const wchar_t* disabledLabel;
	LocalDebugMenuAction action;
};
inline constexpr LocalDebugMenuItem kLocalDebugMenuItems[] = {
	{UiId::Text_ae9c33a3, L"显示玩家噪声等级", UiId{}, L"", LocalDebugMenuAction::ToggleNoise},
	{UiId::Text_534e0aac, L"显示特感可生成区域", UiId{}, L"", LocalDebugMenuAction::ToggleSpawnAreas},
	{UiId::Text_8d17363c, L"显示准星所指实体碰撞箱", UiId{}, L"", LocalDebugMenuAction::ToggleHitboxes},
	{UiId::Text_f3232cb3, L"[4] 显示生还与特感移动路线 【%s】", UiId::Text_99a3a9e6, L"[4] 显示生还与特感移动路线 【关】", LocalDebugMenuAction::ToggleFootsteps},
	{UiId::Text_5d989f75, L"显示地面危险区域碰撞箱（火焰/胆汁等）", UiId{}, L"", LocalDebugMenuAction::ToggleInferno},
	{UiId::Text_9fb8893c, L"显示电锯调试信息", UiId{}, L"", LocalDebugMenuAction::ToggleChainsaw},
	{UiId::Text_2c0e5c0b, L"显示近战轨迹线", UiId{}, L"", LocalDebugMenuAction::ToggleMeleeSwing},
	{UiId::Text_68edbde5, L"显示推击与特感爪击判定线", UiId{}, L"", LocalDebugMenuAction::ToggleShowSwings},
	{UiId::Text_a0275a62, L"显示高爆弹药爆炸范围", UiId{}, L"", LocalDebugMenuAction::ToggleExplosiveRadius},
	{UiId::Text_4f6f31c8, L"显示舌头判定调试", UiId{}, L"", LocalDebugMenuAction::ToggleTongue},
	{UiId::Text_4a10cb8f, L"显示Tank石头飞行轨迹线", UiId{}, L"", LocalDebugMenuAction::ToggleTankRock},
	{UiId::Text_3ff9ef59, L"显示呕吐判定调试（极其容易掉帧）", UiId{}, L"", LocalDebugMenuAction::ToggleVomit},
};
inline constexpr int LocalDebugMenuItemCount() {
	return static_cast<int>(sizeof(kLocalDebugMenuItems) / sizeof(kLocalDebugMenuItems[0]));
}
inline constexpr int LocalDebugMenuPageCount() {
	return (LocalDebugMenuItemCount() + kMenuItemsPerPage - 1) / kMenuItemsPerPage;
}
inline constexpr bool LocalDebugMenuItemsValid() {
	for (int i = 0; i < LocalDebugMenuItemCount(); ++i) {
		const LocalDebugMenuItem& item = kLocalDebugMenuItems[i];
		const bool hasDisabledLabel = item.action == LocalDebugMenuAction::ToggleFootsteps;
		if (hasDisabledLabel != (item.disabledLabelId != UiId{})) return false;
	}
	return LocalDebugMenuItemCount() == 12 && LocalDebugMenuPageCount() == 2
		&& kLocalDebugMenuItems[3].action == LocalDebugMenuAction::ToggleFootsteps;
}
static_assert(LocalDebugMenuItemsValid(), "local debug Cvar menu order or pagination needs review");
inline const LocalDebugMenuItem* LocalDebugMenuItemAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index >= 0 && index < LocalDebugMenuItemCount() ? &kLocalDebugMenuItems[index] : nullptr;
}

enum class LocalListenMenuAction : unsigned char {
	CycleTick,
	CycleNextbotRate,
	ToggleAllowZeroLerp,
	CycleLerp,
	ToggleSoloIdle,
	ToggleNoIdleDelay,
	CycleAirAcceleration,
	OpenCharacterSettings,
	OpenDebugCvars,
	OpenBugTool,
	OpenListenDirector,
	ToggleNoFall,
	ToggleMeleeScriptTiming,
	TogglePausable,
	OpenSlots,
	ToggleBlockSmoker,
};
struct LocalListenMenuItem { LocalListenMenuAction action; int targetPage = -1; };
inline constexpr LocalListenMenuItem kLocalListenMenuItems[] = {
	{LocalListenMenuAction::CycleTick},
	{LocalListenMenuAction::CycleNextbotRate},
	{LocalListenMenuAction::ToggleAllowZeroLerp},
	{LocalListenMenuAction::CycleLerp},
	{LocalListenMenuAction::ToggleSoloIdle},
	{LocalListenMenuAction::ToggleNoIdleDelay},
	{LocalListenMenuAction::CycleAirAcceleration},
	{LocalListenMenuAction::OpenCharacterSettings},
	{LocalListenMenuAction::OpenDebugCvars},
};
inline constexpr LocalListenMenuItem kLocalListenExtraMenuItems[] = {
	{LocalListenMenuAction::OpenBugTool},
	{LocalListenMenuAction::OpenListenDirector},
	{LocalListenMenuAction::ToggleNoFall},
	{LocalListenMenuAction::ToggleMeleeScriptTiming},
	{LocalListenMenuAction::TogglePausable},
	{LocalListenMenuAction::OpenSlots, kMenuPageLocalSlots},
	{LocalListenMenuAction::ToggleBlockSmoker},
};
inline constexpr int LocalListenMenuItemCount() {
	return static_cast<int>(_countof(kLocalListenMenuItems) + _countof(kLocalListenExtraMenuItems));
}
static_assert(LocalListenMenuItemCount() == 16, "local listen page item count");
inline const LocalListenMenuItem* LocalListenMenuItemAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	if (index < (int)_countof(kLocalListenMenuItems)) return &kLocalListenMenuItems[index];
	const int extra = index - (int)_countof(kLocalListenMenuItems);
	if (extra >= 0 && extra < (int)_countof(kLocalListenExtraMenuItems))
		return &kLocalListenExtraMenuItems[extra];
	return nullptr;
}

enum class LocalSlotsMenuAction : unsigned char { Toggle, CycleCapacity };
struct LocalSlotsMenuItem { UiId labelId; const wchar_t* label; LocalSlotsMenuAction action; };
inline constexpr LocalSlotsMenuItem kLocalSlotsMenuItems[] = {
	{UiId::LocalSlotsToggle, L"[1] 扩展槽位 %s", LocalSlotsMenuAction::Toggle},
	{UiId::LocalSlotsCapacity, L"[2] 槽位数 【%d】", LocalSlotsMenuAction::CycleCapacity},
};

enum class LocalBugMenuAction : unsigned char { Toggle, ToggleBoxes, Teleport };
struct LocalBugMenuItem { LocalBugMenuAction action; };
inline constexpr LocalBugMenuItem kLocalBugMenuItems[] = {
	{LocalBugMenuAction::Toggle},
	{LocalBugMenuAction::ToggleBoxes},
	{LocalBugMenuAction::Teleport},
};
static_assert(_countof(kLocalBugMenuItems) == 3 && _countof(kLocalBugMenuItems) <= kMenuItemsPerPage,
	"bug-point tool stays on one page");

enum class LocalDirectorMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct LocalDirectorMenuItem { LocalDirectorMenuAction action; };
inline constexpr LocalDirectorMenuItem kLocalDirectorMenuItems[] = {
	{LocalDirectorMenuAction::Toggle},
	{LocalDirectorMenuAction::AdjustScale},
	{LocalDirectorMenuAction::ResetPosition},
};
static_assert(_countof(kLocalDirectorMenuItems) == 3 && _countof(kLocalDirectorMenuItems) <= kMenuItemsPerPage,
	"listen director panel stays on one page");



bool LocalListenHubMenuKey(int digit);
bool LocalListenHubMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class OnOff, class Col, class PageNav>
void LocalListenHubMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageLocalListen && g_menuPage != kMenuPageLocalBug
		&& g_menuPage != kMenuPageLocalDirector && g_menuPage != kMenuPageLocalDebugCvars
		&& g_menuPage != kMenuPageLocalSlots
		&& g_menuPage != kMenuPageLocalCharacterHub && g_menuPage != kMenuPageLocalCharacterPick)
		return;
	wchar_t buf[192]{};
	if (g_menuPage == kMenuPageLocalListen) {

const int subN = MenuPageSubCount(8);
const bool host = ListenDetectHost();
const COLORREF lockCol = host ? cText : RGB(255, 80, 80);
swprintf_s(buf, 192, UiText(UiId::Text_26917579, L"本地服体验优化 (%d/%d)  v%s"), g_menuSub + 1, subN, SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
line(48, lockCol, host ? UiText(UiId::Text_5454e9d0, L"状态 【本地听服主机 - 可改】") : UiText(UiId::Text_97e432ea, L"状态 【未在本地主机 - 已锁定】"));
if (g_menuSub == 0)
	line(68, cHint, UiText(UiId::Text_1b3af06b, L"自己开的本地服可用（含大厅本地联机）。进别人的服会锁定。"));
else
	line(68, cHint, UiText(UiId::Text_1841999f, L"本地听服调试功能；专服无效。"));

int y = 88;
const int lh = MenuDesignLineH();
if (g_menuSub == 0 || g_menuSub == 1) {
	for (int digit = 1; digit <= LocalListenMenuItemCount(); ++digit) {
		const LocalListenMenuItem* item = LocalListenMenuItemAt(g_menuSub, digit);
		if (!item) break;
		switch (item->action) {
		case LocalListenMenuAction::CycleTick: {
			const wchar_t* tickName = UiText(UiId::Text_c495bc74, L"不改");
			if (g_optLocalTick == 30) tickName = L"30";
			else if (g_optLocalTick == 60) tickName = L"60";
			else if (g_optLocalTick == 100) tickName = L"100";
			else if (g_optLocalTick == 128) tickName = L"128";
			swprintf_s(buf, 192, UiText(UiId::LocalListenTickRow,L"[%d] Tick 【%s】"), digit, tickName);
			line(y, host ? cText : cMuted, buf); y += lh;
			const int eng = ListenLocalEngineTickGuess();
			if (g_optLocalTick == 0)
				y = SurfWrapDesign(y, host ? cHint : cMuted,
					UiText(UiId::Text_2baeb012, L"    不改:完全不碰 tick/速率,可与本地插件共存.档位 不改/30/60/100/128"), MenuHintGap());
			else {
				if (eng != g_optLocalTick)
					swprintf_s(buf, 192, UiText(UiId::Text_4bd0450f, L"    目标 %d - 当前约 %d - 过关后生效"), g_optLocalTick, eng);
				else
					swprintf_s(buf, 192, UiText(UiId::Text_c4dfc6ff, L"    当前约 %d. 128 很吃 CPU"), eng);
				y = SurfWrapDesign(y, host ? cHint : cMuted, buf, MenuHintGap());
			}
			y = SurfWrapDesign(y, host ? RGB(255, 220, 80) : cMuted,
				UiText(UiId::Text_3e171a69, L"    局内改完之后要加载一次才会生效"), MenuHintGap());
			break;
		}
		case LocalListenMenuAction::CycleNextbotRate:
			if (g_optLocalNb == 1)
				swprintf_s(buf, 192, UiText(UiId::Text_0f5c7dcd, L"[2] Nextbot刷新率 【0.066 省CPU】"));
			else if (g_optLocalNb == 2)
				swprintf_s(buf, 192, UiText(UiId::Text_e56dafb9, L"[2] Nextbot刷新率 【0.024 更猛】"));
			else if (g_optLocalNb == 3)
				swprintf_s(buf, 192, UiText(UiId::Text_e8698489, L"[2] Nextbot刷新率 【0.1】"));
			else
				swprintf_s(buf, 192, UiText(UiId::Text_bd38c99a, L"[2] Nextbot刷新率 【不改】"));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? cText : cMuted, buf); y += lh;
			break;
		case LocalListenMenuAction::ToggleAllowZeroLerp:
			swprintf_s(buf, 192, UiText(UiId::Text_d84f14b6, L"[3] 允许 0 lerp %s"), onoff(g_optLocalAllow0Lerp));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? col(g_optLocalAllow0Lerp) : cMuted, buf); y += lh;
			break;
		case LocalListenMenuAction::CycleLerp:
			if (g_optLocalLerp < 0)
				swprintf_s(buf, 192, UiText(UiId::Text_c7859162, L"[4] Lerp 【不改】"));
			else
				swprintf_s(buf, 192, L"[%d] Lerp 【%dms】", digit, g_optLocalLerp);
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? cText : cMuted, buf); y += lh;
			if (g_optLocalLerp == 0 && !g_optLocalAllow0Lerp)
				y = SurfWrapDesign(y, host ? RGB(255, 180, 80) : cMuted,
					UiText(UiId::Text_33397679, L"    选 0 请先开上面的「允许 0 lerp」"), MenuHintGap());
			else
				y = SurfWrapDesign(y, host ? cHint : cMuted, UiText(UiId::Text_f18be0b6,
					L"    不改 / 0 / 24 / 40 / 60 / 100"), MenuHintGap());
			break;
		case LocalListenMenuAction::ToggleSoloIdle:
			swprintf_s(buf, 192, UiText(UiId::Text_a77d8b9b, L"[5] 单人也可闲置 %s"), onoff(g_optLocalIdleSolo));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? col(g_optLocalIdleSolo) : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? cHint : cMuted,
				UiText(UiId::Text_a1d63246, L"    移除闲置条件，并静音导演报错字符串"), MenuHintGap());
			break;
		case LocalListenMenuAction::ToggleNoIdleDelay:
			swprintf_s(buf, 192, UiText(UiId::Text_1ecb10ad, L"[6] 去掉闲置延迟 %s"), onoff(g_optLocalIdleNoDelay));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? col(g_optLocalIdleNoDelay) : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? cHint : cMuted,
				UiText(UiId::Text_cab808c2, L"    修复闲置响应延迟，按即闲置"), MenuHintGap());
			break;
		case LocalListenMenuAction::CycleAirAcceleration:
			if (g_optLocalAa == 100)
				swprintf_s(buf, 192, UiText(UiId::Text_528976c7, L"[7] 空中加速 【100】"));
			else if (g_optLocalAa == 400)
				swprintf_s(buf, 192, UiText(UiId::Text_00b15960, L"[7] 空中加速 【400】"));
			else if (g_optLocalAa == 1000)
				swprintf_s(buf, 192, UiText(UiId::Text_37fa1954, L"[7] 空中加速 【1000】"));
			else
				swprintf_s(buf, 192, UiText(UiId::Text_05366b44, L"[7] 空中加速 【原版 10】"));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? cText : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? cHint : cMuted,
				UiText(UiId::Text_280c5e2a, L"    即sv_airaccelerate，影响空中转向速度"), MenuHintGap());
			break;
		case LocalListenMenuAction::OpenCharacterSettings:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::LocalCharacterEntry,
				L"[8] 人物切换设置 【进入设置】"), _TRUNCATE);
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? cText : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? cHint : cMuted,
				UiText(UiId::LocalCharacterEntryHint,
					L"    进入后可开关功能并选择人物。开启会预缓存八名角色模型，可能影响帧率；默认关闭。"),
				MenuHintGap());
			break;
		case LocalListenMenuAction::OpenDebugCvars:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::LocalDebugCvarEntry,
				L"[9] 有趣的调试 Cvar 【进入设置】"), _TRUNCATE);
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? cText : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? RGB(255, 220, 80) : cMuted,
				UiText(UiId::Text_74807c51, L"    部分调试选项打开后可能降低帧率。"), MenuHintGap());
			break;
		case LocalListenMenuAction::OpenBugTool:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::LocalBugEntry,
				L"[1] 显示无敌Bug点 【进入设置】"), _TRUNCATE);
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? cText : cMuted, buf); y += lh;
			break;
		case LocalListenMenuAction::OpenListenDirector:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::LocalListenDirectorEntry,
				L"[2] 完整导演 HUD 【进入设置】"), _TRUNCATE);
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? cText : cMuted, buf); y += lh;
			break;
		case LocalListenMenuAction::ToggleNoFall:
			swprintf_s(buf, 192, UiText(UiId::LocalNoFall, L"[3] 去除跌落伤害 %s"), onoff(g_optLocalNoFall));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? col(g_optLocalNoFall) : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? cHint : cMuted, UiText(UiId::LocalNoFallHint,
				L"    仅本地服。打开后这一局的跌落伤害不再结算，远程服务器不受影响。"), MenuHintGap());
			break;
		case LocalListenMenuAction::ToggleMeleeScriptTiming:
			swprintf_s(buf, 192, UiText(UiId::LocalMeleeScriptTiming,
				L"[4] 近战攻速与动画长度解耦 %s"), onoff(g_optLocalMeleeScriptTiming));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? col(g_optLocalMeleeScriptTiming) : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? cHint : cMuted, UiText(UiId::LocalMeleeScriptTimingHint,
				L"    仅本地服：过长的左键挥砍冷却按原版上限修正，不加速动画；专服不受影响。"),
				MenuHintGap());
			break;
		case LocalListenMenuAction::TogglePausable:
			swprintf_s(buf, 192, UiText(UiId::LocalPausable,
				L"[5] 允许本地服无条件暂停游戏 %s"), onoff(g_optLocalPausable));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? col(g_optLocalPausable) : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? cHint : cMuted, UiText(UiId::LocalPausableHint,
				L"    仅本地服主机。打开后 ESC 像官方单人一样冻结整局，覆盖 map 建图、大厅本地开房与本地多人联机；连进来的朋友也会一起停。默认关。进别人的服无效。"),
				MenuHintGap());
			break;
		case LocalListenMenuAction::ToggleBlockSmoker:
			swprintf_s(buf, _countof(buf), UiText(UiId::LocalBlockSmoker,
				L"[7] 删除 Smoker %s"), onoff(g_optLocalBlockSmoker));
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? col(g_optLocalBlockSmoker) : cMuted, buf); y += lh;
			y = SurfWrapDesign(y, host ? cHint : cMuted, UiText(UiId::LocalBlockSmokerHint,
				L"仅本地战役、写实、生存模式；下次载图生效。不影响对抗。"), MenuHintGap());
			break;
		case LocalListenMenuAction::OpenSlots:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::LocalSlotsEntry,
				L"[6] 玩家槽位数量 【进入设置】"), _TRUNCATE);
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, host ? cText : cMuted, buf); y += lh;
			break;
		default:
			buf[0] = L'\0';
			break;
		}
	}
}

if (subN > 1) {
	MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
	if (!g_menuLayoutDry) {
		wchar_t tip[96]{};
		if (g_menuSub <= 0)
			wcsncpy(tip, UiText(UiId::Text_b825dd88, L"→ 下一页（→键）"), 95);
		else
			wcsncpy(tip, UiText(UiId::Text_465c2dbc, L"← 上一页（←键）"), 95);
		tip[95] = 0;
		static unsigned long s_localPageTipFont = 0;
		static int s_localPageTipFontEpoch = 0;
		const unsigned long useFont = MenuOutlineTipFont(&s_localPageTipFont, &s_localPageTipFontEpoch);
		const int tipY = MenuSy(g_menuFrameDesignH - MenuFooterReserve() - MenuDesignLineH());
		const int tipX = MenuSx(14);
		const int tipMaxR = MenuSx(MenuFrameDesignW() - 14);
		int tipW = SurfTextWFont(useFont, tip);
		int drawX = tipX;
		if (drawX + tipW > tipMaxR)
			drawX = tipMaxR - tipW;
		if (drawX < tipX) drawX = tipX;
		SurfTextAt(useFont, drawX, tipY, RGB(255, 56, 56), tip);
	}
}

footerNav();

	}
	else if (g_menuPage == kMenuPageLocalBug) {

const bool host = ListenDetectHost();
swprintf_s(buf, 192, UiText(UiId::LocalBugPageTitle, L"显示无敌Bug点  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
line(48, host ? cText : RGB(255, 80, 80),
	host ? UiText(UiId::Text_5454e9d0, L"状态 【本地听服主机 - 可改】") : UiText(UiId::Text_97e432ea, L"状态 【未在本地主机 - 已锁定】"));
int y = 72;
const int lh = MenuDesignLineH();
for (int i = 0; i < (int)_countof(kLocalBugMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF row = host ? cText : cMuted;
	switch (kLocalBugMenuItems[i].action) {
	case LocalBugMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::LocalBugToggle, L"[1] 显示无敌Bug点 %s"), onoff(g_optLocalBug));
		row = host ? col(g_optLocalBug) : cMuted;
		break;
	case LocalBugMenuAction::ToggleBoxes:
		swprintf_s(buf, 192, UiText(UiId::LocalBugBoxes, L"[2] 粉框 %s"), onoff(g_optLocalBugBox));
		row = host ? col(g_optLocalBug && g_optLocalBugBox) : cMuted;
		break;
	case LocalBugMenuAction::Teleport:
		wcsncpy_s(buf, UiText(UiId::LocalBugTeleport, L"[3] 传送到最近无敌Bug点（仅本地服）"), _TRUNCATE);
		break;
	default:
		buf[0] = 0;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, row, buf);
	y += lh;
}
const wchar_t* bugStatus = skeeto_nav::BugStatus();
if (bugStatus && bugStatus[0])
	y = SurfWrapDesign(y, host ? cHint : cMuted, bugStatus, MenuHintGap());
footerNav();

	}
	else if (g_menuPage == kMenuPageLocalSlots) {
		const bool host = ListenDetectHost();
		line(10, cTitle, UiText(UiId::LocalSlotsTitle, L"玩家槽位数量"));
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		for (int i = 0; i < SinglePageMenuItemCount(kLocalSlotsMenuItems); ++i) {
			const auto& item = kLocalSlotsMenuItems[i];
			const wchar_t* label = UiText(item.labelId, item.label);
			const bool toggle = item.action == LocalSlotsMenuAction::Toggle;
			if (toggle)
				swprintf_s(buf, _countof(buf), label, onoff(g_optLocalExpandedSlots));
			else
				swprintf_s(buf, _countof(buf), label, g_optLocalSlotCapacity);
			line(y, host ? (toggle ? col(g_optLocalExpandedSlots) : cText) : cMuted, buf);
			y += lh;
		}
		y = SurfWrapDesign(y, cHint, UiText(UiId::LocalSlotsHint,
			L"仅本地服。新开本地服后生效，不增加大厅人数。"), MenuHintGap());
		SurfWrapDesign(y, RGB(255, 80, 80), UiText(UiId::LocalSlotsRisk,
			L"31 槽为默认。32 槽可能导致游戏崩溃。"), MenuHintGap());
		footerNav();
	}
	else if (g_menuPage == kMenuPageLocalDirector) {

const bool host = ListenDetectHost();
swprintf_s(buf, 192, UiText(UiId::LocalDirectorPageTitle, L"完整导演 HUD  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
line(48, host ? cText : RGB(255, 80, 80),
	host ? UiText(UiId::Text_5454e9d0, L"状态 【本地听服主机 - 可改】") : UiText(UiId::Text_97e432ea, L"状态 【未在本地主机 - 已锁定】"));
int y = 72;
const int lh = MenuDesignLineH();
for (int i = 0; i < (int)_countof(kLocalDirectorMenuItems); ++i) {
	COLORREF row = host ? cText : cMuted;
	switch (kLocalDirectorMenuItems[i].action) {
	case LocalDirectorMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::LocalDirectorToggle, L"[1] 听服导演面板 %s"), onoff(g_optLocalDirector));
		row = host ? col(g_optLocalDirector) : cMuted;
		break;
	case LocalDirectorMenuAction::AdjustScale:
		swprintf_s(buf, 192, UiText(UiId::LocalDirectorScale, L"[2] 整体 【%d%%】  - / + 调节    字号 【%d】  Shift+ - / +"),
			g_localDirectorScale, g_localDirectorFont);
		row = cAdjust;
		break;
	case LocalDirectorMenuAction::ResetPosition:
		wcsncpy_s(buf, UiText(UiId::LocalDirectorReset, L"[3] 复位位置（右上）"), _TRUNCATE);
		break;
	default:
		buf[0] = 0;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), i + 1);
	line(y, row, buf);
	y += lh;
	if (kLocalDirectorMenuItems[i].action == LocalDirectorMenuAction::AdjustScale)
		y = SurfWrapDesign(y, cHint, UiText(UiId::LocalDirectorMoveHint, L"    方向键挪位置，按住连移，Shift 大步。打开本页时用示例行预览。"), MenuHintGap());
}
y = SurfWrapDesign(y, host ? cHint : cMuted, UiText(UiId::LocalDirectorToggleHint,
	L"    只在自己开的本地服显示。放松阶段里，倒计时和路程谁先到谁结束；路程走完后倒计时不再显示。锁定是导演暂时不换节奏。"), MenuHintGap());
footerNav();

	}
	else if (g_menuPage == kMenuPageLocalDebugCvars) {

const bool host = ListenDetectHost();
const int subN = MenuPageSubCount(kMenuPageLocalDebugCvars);
swprintf_s(buf, 192, UiText(UiId::Text_31ce7cfe, L"有趣的调试 Cvar (%d/%d)  v%s"), g_menuSub + 1, subN, SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
line(48, host ? cHint : RGB(255, 80, 80),
	host ? UiText(UiId::Text_f58e87a6, L"仅本地服生效；关闭后恢复启用前的值。") : UiText(UiId::Text_4edadd9f, L"未在本地主机，所有项目已锁定。"));
int y = 82;
const int lh = MenuDesignLineH();
auto debugLine = [&](int row, bool on) {
	const LocalDebugMenuItem* item = LocalDebugMenuItemAt(g_menuSub, row);
	if (!item) return;
	if (item->action == LocalDebugMenuAction::ToggleFootsteps) {
		if (g_optLocalDebugFootsteps > 0)
			swprintf_s(buf, 192, UiText(item->labelId, item->label),
				g_optLocalDebugFootsteps == 1 ? UiText(UiId::Text_d7878eec, L"客户端") :
				(g_optLocalDebugFootsteps == 2 ? UiText(UiId::Text_4d061b47, L"服务器") : UiText(UiId::Text_966ad0c5, L"双端都显示")));
		else
			wcsncpy_s(buf, _countof(buf), UiText(item->disabledLabelId, item->disabledLabel), _TRUNCATE);
		MenuRenumberItem(buf, _countof(buf), row);
	} else {
		swprintf_s(buf, 192, L"[%d] %s %s", row, UiText(item->labelId, item->label), onoff(on));
	}
	line(y, host ? col(on) : cMuted, buf); y += lh;
};
if (g_menuSub == 0) {
	debugLine(1, g_optLocalDebugNoise);
	debugLine(2, g_optLocalDebugSpawnAreas);
	debugLine(3, g_optLocalDebugHitboxes);
	line(y, host ? cHint : cMuted, UiText(UiId::Text_2f046268, L"    先把准星对着实体，再按下此选项")); y += lh;
	debugLine(4, g_optLocalDebugFootsteps > 0);
	line(y, host ? cAdjust : cMuted, UiText(UiId::Text_0949d1b9, L"    按 [4] 开关；按 - / + 切换客户端 / 服务器 / 双端")); y += lh;
	debugLine(5, g_optLocalDebugInferno);
	debugLine(6, g_optLocalDebugChainsaw);
	debugLine(7, g_optClientForceMeleeSwing);
	debugLine(8, g_optLocalDebugShowSwings);
	debugLine(9, g_optLocalDebugExplosiveRadius);
} else {
	debugLine(1, g_optLocalDebugTongue);
	debugLine(2, g_optLocalDebugTankRock);
	debugLine(3, g_optLocalDebugVomit);
}
MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
if (!g_menuLayoutDry) {
	const int pageCount = LocalDebugMenuPageCount();
	const wchar_t* tip = g_menuSub <= 0 ? UiText(UiId::Text_b825dd88, L"→ 下一页（→键）")
		: g_menuSub >= pageCount - 1 ? UiText(UiId::Text_465c2dbc, L"← 上一页（←键）")
		: UiText(UiId::Text_240b755c, L"←/→ 翻页（方向键）");
	SurfTextAt(g_menuFont, MenuSx(14),
		MenuSy(g_menuFrameDesignH - MenuFooterReserve() - MenuDesignLineH()),
		RGB(255, 56, 56), tip);
}
footerNav();

	}
	else if (g_menuPage == kMenuPageLocalCharacterHub) {

swprintf_s(buf, 192, UiText(UiId::LocalCharacterPageTitle, L"人物切换设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
const bool host = ListenDetectHost();
const bool ok = host && g_optLocalCharChange;
int y = 48;
const int lh = MenuDesignLineH();
line(y, ok ? cText : RGB(255, 80, 80),
	!host ? UiText(UiId::Text_97e432ea, L"状态 【未在本地主机 - 已锁定】")
	: (g_optLocalCharChange ? UiText(UiId::Text_8cc35b35, L"状态 【可换】") : UiText(UiId::Text_a902878d, L"状态 【功能未开】")));
y += lh;
y = SurfWrapDesign(y, cHint, UiText(UiId::Text_e2b43d12, L"需在生还者队。一代/二代图都会预缓存全套模型。"), MenuHintGap());
y = SurfWrapDesign(y, cHint, UiText(UiId::Text_98ae4020, L"控制台：skeeto_character 人物英文名；支持单字母缩写。"), MenuHintGap());
y += 2;
for (int i = 0; i < SinglePageMenuItemCount(kLocalCharacterHubMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kLocalCharacterHubMenuItems[i].action) {
	case LocalCharacterHubMenuAction::ToggleCharChange:
		swprintf_s(buf, 192, UiText(UiId::LocalCharacterToggleRow, L"[1] 人物切换功能 %s"), onoff(g_optLocalCharChange));
		rowColor = host ? col(g_optLocalCharChange) : cMuted;
		break;
	case LocalCharacterHubMenuAction::OpenPick:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::LocalCharacterPickEntry, L"[2] 选择人物 【进入设置】"), _TRUNCATE);
		rowColor = ok ? cText : cMuted;
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh;
	if (kLocalCharacterHubMenuItems[i].action == LocalCharacterHubMenuAction::ToggleCharChange) {
		y = SurfWrapDesign(y, host ? cHint : cMuted,
			UiText(UiId::LocalCharacterToggleHint,
				L"    开启后预缓存八名角色模型，可能影响帧率；默认关闭。控制台：skeeto_character_change 1/0"), MenuHintGap());
	} else if (kLocalCharacterHubMenuItems[i].action == LocalCharacterHubMenuAction::OpenPick) {
		y = SurfWrapDesign(y, ok ? cHint : cMuted,
			ok ? UiText(UiId::LocalCharacterPickHint, L"    进入后选择 Nick、Rochelle、Coach、Ellis、Bill、Zoey、Francis 或 Louis。")
				: UiText(UiId::LocalCharacterPickLockedHint, L"    请先在本地主机开启人物切换功能。"), MenuHintGap());
	}
}
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_ff493cdf, L"聊天框：!csm 打开本页；!n !r !c !e !b !z !f !l 直接换对应人物。"), MenuHintGap());
y = SurfWrapDesign(y, RGB(255, 220, 80),
	UiText(UiId::Text_aa439ead, L"聊天指令会作为普通聊天消息发出；功能关闭或不在本地服时不会执行。"), MenuHintGap());
footerNav();

	}
	else if (g_menuPage == kMenuPageLocalCharacterPick) {

swprintf_s(buf, 192, UiText(UiId::LocalCharacterPickPageTitle, L"选择人物  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
const bool ok = ListenDetectHost() && g_optLocalCharChange;
line(48, ok ? cHint : RGB(255, 80, 80),
	ok ? UiText(UiId::LocalCharacterPickHint, L"选择一个生还者人物。")
		: UiText(UiId::LocalCharacterPickLockedHint, L"请先在本地主机开启人物切换功能。"));
static constexpr UiTextList<8> kNames = {{
{UiId::Text_85d71413, L"[1] Nick 尼克"},
{UiId::Text_fe94564c, L"[2] Rochelle 黑妹"},
{UiId::Text_ee831b2a, L"[3] Coach 教练"},
{UiId::Text_2a213154, L"[4] Ellis 艾利斯"},
{UiId::Text_42e8ed46, L"[5] Bill 比尔"},
{UiId::Text_e2904f2d, L"[6] Zoey 佐伊"},
{UiId::Text_9b0f765a, L"[7] Francis 弗朗西斯"},
{UiId::Text_4147146c, L"[8] Louis 路易斯"}
}};
int y = 78;
for (int i = 0; i < 8; ++i) {
	line(y, ok ? cText : cMuted, kNames[i]);
	y += MenuDesignLineH() + 4;
}
footerNav();

	}
}
