#pragma once
#include "hud/shared/skeeto_interaction_skin.h"
#include "menu/pages/skeeto_interaction_style_menu.h"
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

#include "settings/skeeto_client_visual_settings.h"
#include "settings/skeeto_clientux_settings.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "menu/pages/skeeto_client_feature_menu_externs.h"
#include "clientux/system/skeeto_script_extras_externs.h"
#include "hud/satellite/skeeto_hud.h"
#include "settings/skeeto_client_visual_settings.h"
#include "clientux/combat/skeeto_client_dmg_num_externs.h"
#include "clientux/combat/skeeto_stagger_hud_externs.h"
#include "menu/pages/skeeto_local_listen_menu.h"
#include "clientux/system/skeeto_tank_predict_externs.h"
#include "hud/world/skeeto_tank_rock_path.h"
enum class SilentSiMenuAction : unsigned char { Toggle, ToggleProximity, CycleSource };
struct SilentSiMenuItem { SilentSiMenuAction action; };
inline constexpr SilentSiMenuItem kSilentSiMenuItems[] = {
	{SilentSiMenuAction::Toggle}, {SilentSiMenuAction::ToggleProximity}, {SilentSiMenuAction::CycleSource},
};
static_assert(_countof(kSilentSiMenuItems) == 3 && _countof(kSilentSiMenuItems) <= kMenuItemsPerPage,
	"silent SI settings must stay within one numbered page");

inline const wchar_t* SilentSiSourceName() {
	return g_optClientSilentSiSource == 1 ? UiText(UiId::Text_eb05cb72, L"原版出场音乐")
		: UiText(UiId::Text_0e079f78, L"原版 alert");
}
inline const wchar_t* SilentSiSourceHint() {
	return g_optClientSilentSiSource == 1
		? UiText(UiId::Text_7968000d, L"    用原版每种特感的出场音乐（sound/music/bacteria）替代 alert。文件本身是单声道，方向感来自 [2] 的近距离补声；需要先开启游戏音乐音量。")
		: UiText(UiId::Text_6f8bd946, L"    原版特感的 alert 提示音。按 [3] 切换来源。");
}

enum class WorldHudMenuAction : unsigned char {
	ToggleHideAll,
	OpenPage,
	ToggleTeamHud,
	ToggleWitchKill,
	ToggleTankKill,
	ToggleRescue,
	ToggleMeleeSkeet,
	ToggleLevel,
	ToggleSkeet,
	ToggleTongueCut,
	ToggleMeleeCrown,
	ToggleCrown,
	ToggleActionProgress,
	ToggleBileMark,
	ToggleTankSlayer,
	ToggleWitchStartle,
	ToggleBlackWhite,
	ToggleFriendlyFire,
	ToggleFriendlyFireDamage,
	ToggleTankRockPath,
	ToggleRockSkeet,
};
struct WorldHudMenuItem {
	UiId nameId;
	const wchar_t* name;
	UiId descId;
	const wchar_t* desc;
	WorldHudMenuAction action;
	int targetPage;
};
inline constexpr WorldHudMenuItem kWorldHudMenu[] = {
	{UiId::Text_4d197a17, L"关闭所有 Skeeto 世界 HUD", UiId::Text_49a6b371, L"    不改变各世界 HUD 的开关状态；控制台指令：skeeto_world_hud_toggle", WorldHudMenuAction::ToggleHideAll, -1},
	{UiId::Text_be3a68e7, L"特感血条", UiId::Text_0652ed96, L"    受到自己伤害后显示，死亡立即消失", WorldHudMenuAction::OpenPage, kMenuPageInfectedHp},
	{UiId::Text_691e55bd, L"伤害数字", UiId::Text_1ebb416d, L"    只对特感/Tank，在模型外侧显示", WorldHudMenuAction::OpenPage, kMenuPageClientDmgNum},
	{UiId::Text_708a91b2, L"队友头顶血条", UiId::Text_6dbf7f91, L"    常驻显示远端队友当前可用血量，不显示最大值；写实模式禁用", WorldHudMenuAction::ToggleTeamHud, -1},
	{UiId::Text_b3384f73, L"特感硬直 / 踉跄提示", UiId::Text_fae72e36, L"    进入子菜单，可选择黄色竖条或倒三角沙漏倒计时", WorldHudMenuAction::OpenPage, kMenuPageStaggerHud},
	{UiId::Text_97dbf93d, L"Witch 击杀提示", UiId::Text_2bac349b, L"    Witch 死亡后，在本次伤害贡献最高的队友头顶显示约 5 秒金色奖杯（不画在自己头上）", WorldHudMenuAction::ToggleWitchKill, -1},
	{UiId::Text_11de06e3, L"Tank 击杀提示", UiId::Text_ded4bbd3, L"    Tank 死亡后，在本次伤害贡献最高的队友头顶显示约 5 秒金色奖杯（不画在自己头上）", WorldHudMenuAction::ToggleTankKill, -1},
	{UiId::Text_538a25d3, L"关键保护 / 解控", UiId::Text_be4836aa, L"    队友救起自己或解除自己被控时，在施救者头顶显示约 2 秒盾牌十字", WorldHudMenuAction::ToggleRescue, -1},
	{UiId::Text_664cfd96, L"刀爆空中 Hunter / Jockey", UiId::Text_911c7619, L"    复用 Melee Skeet 判定，在死亡位置显示约 2 秒刀爆图标", WorldHudMenuAction::ToggleMeleeSkeet, kMenuPageWorldNoticeMeleeSkeet},
	{UiId::Text_6290192b, L"刀杀冲锋 Charger（Level）", UiId::Text_fa517d34, L"    复用特殊击杀 Level 判定，在死亡位置显示约 2 秒刀牛图标", WorldHudMenuAction::ToggleLevel, kMenuPageWorldNoticeLevel},
	{UiId::Text_c35c7800, L"枪空爆 Hunter / Jockey（Skeet）", UiId::Text_dc1d5738, L"    普通/爆头 Skeet 均计入，在死亡位置显示约 2 秒空爆图标", WorldHudMenuAction::ToggleSkeet, kMenuPageWorldNoticeSkeet},
	{UiId::Text_45ba8f75, L"砍断 Smoker 舌头", UiId::Text_7b4b0f7f, L"    自己近战切断舌头时，在 Smoker 头顶显示约 2 秒断舌图标", WorldHudMenuAction::ToggleTongueCut, kMenuPageWorldNoticeTongueCut},
	{UiId::Text_89906160, L"近战击杀 Witch（Melee Crown）", UiId::Text_bbbfa274, L"    自己近战击杀 Witch 时，在死亡位置显示约 2 秒近战击杀图标", WorldHudMenuAction::ToggleMeleeCrown, kMenuPageWorldNoticeMeleeCrown},
	{UiId::Text_e995489f, L"枪杀 Witch（Crown / Perfect）", UiId::Text_bdf01aec, L"    自己非近战击杀 Witch；一枪秒杀会显示独立 Perfect 样式", WorldHudMenuAction::ToggleCrown, kMenuPageWorldNoticeCrown},
	{UiId::Text_d3c0f75f, L"队友互动进度条", UiId::Text_df8ac56d, L"    医疗包、救援及通用长按 E 期间，在操作者头顶显示精确进度", WorldHudMenuAction::ToggleActionProgress, kMenuPageWorldInteraction},
	{UiId::Text_c3c9f09e, L"队友胆汁感染标记", UiId::Text_01330eae, L"    队友被 Boomer 胆汁命中后显示，感染解除时立即消失", WorldHudMenuAction::ToggleBileMark, -1},
	{UiId::Text_502222e0, L"击杀 Tank（Tank Slayer）", UiId::Text_7f5c6152, L"    自己击杀 Tank 后，在死亡位置显示约 2.6 秒重装猎杀徽章", WorldHudMenuAction::ToggleTankSlayer, kMenuPageWorldNoticeTankSlayer},
	{UiId::Text_b7ee4fe2, L"队友惊扰女巫警示图标", UiId::Text_c96e2a1e, L"    队友首次惊扰女巫时，在其头顶显示约 5 秒三角爪痕警示；自己惊扰不显示", WorldHudMenuAction::ToggleWitchStartle, -1},
	{UiId::Text_20ebe881, L"队友黑白状态提示", UiId::Text_74f7643d, L"    队友进入黑白状态（二倒被救起）时，在其血条旁常驻显示裂心心电图标记，恢复后消失", WorldHudMenuAction::ToggleBlackWhite, kMenuPageWorldNoticeBlackWhite},
	{UiId::TeamWorldNames, L"无条件显示人物ID", UiId::TeamWorldNamesDesc, L"    常驻显示其他幸存者名字，忽略遮挡、距离和准星范围；写实模式禁用", WorldHudMenuAction::OpenPage, kMenuPageWorldNamesColor},
	{UiId::WorldFriendlyFireOption, L"队友黑枪警示", UiId::WorldFriendlyFireOptionDesc, L"    队友黑枪打中自己时，在攻击者头顶显示原有红色警示图标约 2 秒。", WorldHudMenuAction::ToggleFriendlyFire, -1},
	{UiId::WorldFriendlyFireDamageNum, L"队友黑枪伤害数字", UiId::WorldFriendlyFireDamageNumDesc, L"    自己误伤队友时，在队友头顶显示放大的黄色/红色伤害数字；15 点及以上为重度。默认关。", WorldHudMenuAction::ToggleFriendlyFireDamage, -1},
	{UiId::ThrowLandEntry, L"投掷物落点预览", UiId::Text_62a83e9f, L"    预览燃烧瓶/土制炸弹/胆汁的轨迹与落点；默认按住左键时显示", WorldHudMenuAction::OpenPage, kMenuPageThrowLand},
	{UiId::TankPredictEntry, L"Tank 行为预测", UiId::TankPredictEntryDesc, L"    跟随 Tank 画出拳计时、朝向、攻击范围和看向目标；估算值，不是命中判定", WorldHudMenuAction::OpenPage, kMenuPageWorldTankPredict},
	{UiId::TankRockPath, L"Tank 石头轨迹", UiId::TankRockPathHint, L"    实线是已飞过的轨迹，虚线为短程估算；支持专服", WorldHudMenuAction::ToggleTankRockPath, -1},
	{UiId::WorldNoticeRockSkeet, L"爆石（Rock Skeet）", UiId::WorldNoticeRockSkeetDesc, L"    自己打碎飞行中的 Tank 石头时显示约 2 秒；枪和近战均可触发", WorldHudMenuAction::ToggleRockSkeet, kMenuPageWorldNoticeRockSkeet},
};
inline constexpr WorldNoticeBadge WorldNoticeMenuBadge(int page) {
	switch (page) {
	case kMenuPageWorldNoticeMeleeSkeet: return WorldNoticeBadge::MeleeSkeet;
	case kMenuPageWorldNoticeLevel: return WorldNoticeBadge::Level;
	case kMenuPageWorldNoticeSkeet: return WorldNoticeBadge::Skeet;
	case kMenuPageWorldNoticeTongueCut: return WorldNoticeBadge::TongueCut;
	case kMenuPageWorldNoticeMeleeCrown: return WorldNoticeBadge::MeleeCrown;
	case kMenuPageWorldNoticeCrown: return WorldNoticeBadge::Crown;
	case kMenuPageWorldNoticeRockSkeet: return WorldNoticeBadge::RockSkeet;
	case kMenuPageWorldNoticeTankSlayer: return WorldNoticeBadge::TankSlayer;
	case kMenuPageWorldNoticeBlackWhite: return WorldNoticeBadge::BlackWhite;
	default: return WorldNoticeBadge::Count;
	}
}

struct WorldNoticeMenuTarget { const WorldHudMenuItem* item; int parentSub; };
inline constexpr bool IsWorldNoticeSettingsPage(int page) {
	return page == kMenuPageWorldInteraction || WorldNoticeMenuBadge(page) != WorldNoticeBadge::Count;
}
inline WorldNoticeMenuTarget WorldNoticeMenuTargetForPage(int page) {
	if (IsWorldNoticeSettingsPage(page)) {
		for (int i = 0; i < _countof(kWorldHudMenu); ++i)
			if (kWorldHudMenu[i].targetPage == page) return { &kWorldHudMenu[i], i / kMenuItemsPerPage };
	}
	return {};
}

inline WorldNoticeBadge WorldNoticeMenuStyleBadge(int page, int digit) {
	if (digit == 2) return WorldNoticeMenuBadge(page);
	if (digit == 3 && page == kMenuPageWorldNoticeCrown) return WorldNoticeBadge::PerfectCrown;
	return WorldNoticeBadge::Count;
}

inline constexpr int WorldHudMenuItemCount() {
	return static_cast<int>(sizeof(kWorldHudMenu) / sizeof(kWorldHudMenu[0]));
}
inline constexpr int WorldHudMenuPageCount() {
	return (WorldHudMenuItemCount() + kMenuItemsPerPage - 1) / kMenuItemsPerPage;
}
inline constexpr bool WorldHudMenuItemsValid() {
	for (int i = 0; i < WorldHudMenuItemCount(); ++i) {
		const WorldHudMenuItem& item = kWorldHudMenu[i];
		if ((item.action == WorldHudMenuAction::OpenPage || IsWorldNoticeSettingsPage(item.targetPage))
			!= (item.targetPage >= 0)) return false;
	}
	return WorldHudMenuItemCount() == 26 && WorldHudMenuPageCount() == 3;
}
static_assert(WorldHudMenuItemsValid(), "world HUD menu order, targets, or pagination need review");
inline const WorldHudMenuItem* WorldHudMenuItemAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index >= 0 && index < WorldHudMenuItemCount() ? &kWorldHudMenu[index] : nullptr;
}
inline bool WorldHudMenuItemEnabled(WorldHudMenuAction action) {
	switch (action) {
	case WorldHudMenuAction::ToggleHideAll: return g_optHideAllWorldHud;
	case WorldHudMenuAction::ToggleTankRockPath: return TankRockPathEnabled();
	case WorldHudMenuAction::ToggleRockSkeet: return g_optWorldRockSkeet;
	case WorldHudMenuAction::ToggleTeamHud: return g_optTeamWorldHud;
	case WorldHudMenuAction::ToggleWitchKill: return g_optWorldWitchKill;
	case WorldHudMenuAction::ToggleTankKill: return g_optWorldTankKill;
	case WorldHudMenuAction::ToggleRescue: return g_optWorldRescue;
	case WorldHudMenuAction::ToggleMeleeSkeet: return g_optWorldMeleeSkeet;
	case WorldHudMenuAction::ToggleLevel: return g_optWorldLevel;
	case WorldHudMenuAction::ToggleSkeet: return g_optWorldSkeet;
	case WorldHudMenuAction::ToggleTongueCut: return g_optWorldTongueCut;
	case WorldHudMenuAction::ToggleMeleeCrown: return g_optWorldMeleeCrown;
	case WorldHudMenuAction::ToggleCrown: return g_optWorldCrown;
	case WorldHudMenuAction::ToggleActionProgress: return g_optWorldActionProgress;
	case WorldHudMenuAction::ToggleBileMark: return g_optWorldBileMark;
	case WorldHudMenuAction::ToggleTankSlayer: return g_optWorldTankSlayer;
	case WorldHudMenuAction::ToggleWitchStartle: return g_optWorldWitchStartle;
	case WorldHudMenuAction::ToggleBlackWhite: return g_optWorldBlackWhite;
	case WorldHudMenuAction::ToggleFriendlyFire: return g_optWorldFriendlyFire;
	case WorldHudMenuAction::ToggleFriendlyFireDamage: return g_optWorldFriendlyFireDmgNum;
	case WorldHudMenuAction::OpenPage: return false;
	}
	return false;
}

inline constexpr int ThrowLandParentSubpage() {
	for (int i = 0; i < WorldHudMenuItemCount(); ++i)
		if (kWorldHudMenu[i].targetPage == kMenuPageThrowLand) return i / kMenuItemsPerPage;
	return -1;
}
static_assert(ThrowLandParentSubpage() >= 0, "throw preview needs a world HUD entry");
inline int ThrowLandParentSubpageForMenu() { return ThrowLandParentSubpage(); }
inline constexpr int WorldTankPredictParentSubpage() {
	for (int i = 0; i < WorldHudMenuItemCount(); ++i)
		if (kWorldHudMenu[i].targetPage == kMenuPageWorldTankPredict) return i / kMenuItemsPerPage;
	return -1;
}
static_assert(WorldTankPredictParentSubpage() >= 0, "Tank attack prediction needs a world HUD entry");
enum class StaggerHudMenuAction : unsigned char { Toggle, CycleStyle };
struct StaggerHudMenuItem { StaggerHudMenuAction action; };
inline constexpr StaggerHudMenuItem kStaggerHudMenuItems[] = {
	{StaggerHudMenuAction::Toggle}, {StaggerHudMenuAction::CycleStyle},
};
static_assert(_countof(kStaggerHudMenuItems) == 2 && _countof(kStaggerHudMenuItems) <= kMenuItemsPerPage,
	"stagger HUD settings must stay within one numbered page");

enum class WorldTankPredictMenuAction : unsigned char {
	ToggleMaster, ToggleTimer, ToggleFacing, ToggleRange, ToggleTarget
};
struct WorldTankPredictMenuItem { WorldTankPredictMenuAction action; };
inline constexpr WorldTankPredictMenuItem kWorldTankPredictMenuItems[] = {
	{WorldTankPredictMenuAction::ToggleMaster},
	{WorldTankPredictMenuAction::ToggleTimer},
	{WorldTankPredictMenuAction::ToggleFacing},
	{WorldTankPredictMenuAction::ToggleRange},
	{WorldTankPredictMenuAction::ToggleTarget},
};
static_assert(_countof(kWorldTankPredictMenuItems) == 5
	&& _countof(kWorldTankPredictMenuItems) <= kMenuItemsPerPage,
	"Tank attack prediction settings must stay within one numbered page");


enum class BotNamesMenuAction : unsigned char {
	Toggle, OpenEditRole0, OpenEditRole1, OpenEditRole2, OpenEditRole3, OpenEditRole4, OpenEditRole5, OpenEditRole6, OpenEditRole7,
};
struct BotNamesMenuItem { BotNamesMenuAction action; };
inline constexpr BotNamesMenuItem kBotNamesMenuItems[] = {
	{BotNamesMenuAction::Toggle}, {BotNamesMenuAction::OpenEditRole0}, {BotNamesMenuAction::OpenEditRole1},
	{BotNamesMenuAction::OpenEditRole2}, {BotNamesMenuAction::OpenEditRole3}, {BotNamesMenuAction::OpenEditRole4},
	{BotNamesMenuAction::OpenEditRole5}, {BotNamesMenuAction::OpenEditRole6}, {BotNamesMenuAction::OpenEditRole7},
};
static_assert(_countof(kBotNamesMenuItems) == 9 && _countof(kBotNamesMenuItems) <= kMenuItemsPerPage,
	"bot names menu must stay within one numbered page");

enum class SpotlightVisionMenuAction : unsigned char {
	Toggle, SelectBrightness, SelectRadius, SelectColorR, SelectColorG, SelectColorB,
	PresetNatural, PresetWarm, PresetCool,
};
struct SpotlightVisionMenuItem { SpotlightVisionMenuAction action; };
inline constexpr SpotlightVisionMenuItem kSpotlightVisionMenuItems[] = {
	{SpotlightVisionMenuAction::Toggle}, {SpotlightVisionMenuAction::SelectBrightness},
	{SpotlightVisionMenuAction::SelectRadius}, {SpotlightVisionMenuAction::SelectColorR},
	{SpotlightVisionMenuAction::SelectColorG}, {SpotlightVisionMenuAction::SelectColorB},
	{SpotlightVisionMenuAction::PresetNatural}, {SpotlightVisionMenuAction::PresetWarm},
	{SpotlightVisionMenuAction::PresetCool},
};
static_assert(_countof(kSpotlightVisionMenuItems) == 9 && _countof(kSpotlightVisionMenuItems) <= kMenuItemsPerPage,
	"spotlight vision settings must stay within one numbered page");


enum class ThrowLandMenuAction : unsigned char { ToggleEnabled, CycleStyle, CycleRefreshRate, CycleShowMode };
struct ThrowLandMenuItem { ThrowLandMenuAction action; };
inline constexpr ThrowLandMenuItem kThrowLandMenuItems[] = {
	{ThrowLandMenuAction::ToggleEnabled}, {ThrowLandMenuAction::CycleStyle},
	{ThrowLandMenuAction::CycleRefreshRate}, {ThrowLandMenuAction::CycleShowMode},
};
enum class ParryFlashMenuAction : unsigned char {
	CycleSound,
	ToggleMaster,
	ToggleWhiteFlash,
	CycleFlashDuration,
	ToggleHunter,
	ToggleJockey,
	ToggleLevel,
	ToggleRock,
	ToggleTongue,
	ToggleBoomer,
	ToggleWitch,
	ToggleSkeet,
	ToggleMeleeSkeet,
};
struct ParryFlashMenuItem {
	ParryFlashMenuAction action;
	UiId labelId;
	const wchar_t* label;
};
inline constexpr ParryFlashMenuItem kParryFlashMenuItems[] = {
	{ParryFlashMenuAction::ToggleMaster, UiId::ScriptParryMaster, L"[1] 弹反短闪，即PARRY %s"},
	{ParryFlashMenuAction::CycleSound, UiId::ScriptParrySound, L"[2] 提示音 【%s】"},
	{ParryFlashMenuAction::ToggleWhiteFlash, UiId::ScriptParryWhiteFlash, L"[3] 白光显示 %s"},
	{ParryFlashMenuAction::CycleFlashDuration, UiId::ScriptParryFlashDuration, L"[4] 白光时长【0.%d 秒】"},
	{ParryFlashMenuAction::ToggleHunter, UiId::ScriptParryHunter, L"[5] Hunter 空中推开 %s"},
	{ParryFlashMenuAction::ToggleJockey, UiId::ScriptParryJockey, L"[6] Jockey 推开 %s"},
	{ParryFlashMenuAction::ToggleLevel, UiId::ScriptParryLevel, L"[7] Charger 平地近战 %s"},
	{ParryFlashMenuAction::ToggleRock, UiId::ScriptParryRock, L"[8] 打碎 Tank 石头 %s"},
	{ParryFlashMenuAction::ToggleTongue, UiId::ScriptParryTongue, L"[9] 砍断舌头 %s"},
	{ParryFlashMenuAction::ToggleBoomer, UiId::ScriptParryBoomer, L"[1] 击杀 Boomer %s"},
	{ParryFlashMenuAction::ToggleWitch, UiId::ScriptParryWitch, L"[2] 击杀 Witch %s"},
	{ParryFlashMenuAction::ToggleSkeet, UiId::ScriptParrySkeet, L"[3] 空中击杀（含爆头） %s"},
	{ParryFlashMenuAction::ToggleMeleeSkeet, UiId::ScriptParryMeleeSkeet, L"[4] 近战空中击杀 %s"},
};
inline constexpr int ParryFlashMenuItemCount() {
	return static_cast<int>(sizeof(kParryFlashMenuItems) / sizeof(kParryFlashMenuItems[0]));
}
inline constexpr int ParryFlashMenuPageCount() {
	return (ParryFlashMenuItemCount() + kMenuItemsPerPage - 1) / kMenuItemsPerPage;
}
inline constexpr bool ParryFlashMenuItemsValid() {
	return ParryFlashMenuItemCount() == 13 && ParryFlashMenuPageCount() == 2
		&& kParryFlashMenuItems[0].action == ParryFlashMenuAction::ToggleMaster
		&& kParryFlashMenuItems[1].action == ParryFlashMenuAction::CycleSound
		&& kParryFlashMenuItems[2].action == ParryFlashMenuAction::ToggleWhiteFlash
		&& kParryFlashMenuItems[3].action == ParryFlashMenuAction::CycleFlashDuration
		&& kParryFlashMenuItems[12].action == ParryFlashMenuAction::ToggleMeleeSkeet;
}
static_assert(ParryFlashMenuItemsValid(), "parry flash menu order or pagination needs review");
inline const ParryFlashMenuItem* ParryFlashMenuItemAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index >= 0 && index < ParryFlashMenuItemCount() ? &kParryFlashMenuItems[index] : nullptr;
}
inline bool* ParryFlashMenuValue(ParryFlashMenuAction action) {
	switch (action) {
	case ParryFlashMenuAction::CycleSound:
	case ParryFlashMenuAction::CycleFlashDuration: return nullptr;
	case ParryFlashMenuAction::ToggleMaster: return &g_optParry;
	case ParryFlashMenuAction::ToggleWhiteFlash: return &g_optParryWhiteFlash;
	case ParryFlashMenuAction::ToggleHunter: return &g_optParryHunter;
	case ParryFlashMenuAction::ToggleJockey: return &g_optParryJockey;
	case ParryFlashMenuAction::ToggleLevel: return &g_optParryLevel;
	case ParryFlashMenuAction::ToggleRock: return &g_optParryRock;
	case ParryFlashMenuAction::ToggleTongue: return &g_optParryTongue;
	case ParryFlashMenuAction::ToggleBoomer: return &g_optParryBoomer;
	case ParryFlashMenuAction::ToggleWitch: return &g_optParryWitch;
	case ParryFlashMenuAction::ToggleSkeet: return &g_optParrySkeet;
	case ParryFlashMenuAction::ToggleMeleeSkeet: return &g_optParryMeleeSkeet;
	}
	return nullptr;
}

bool ClientFeatureHubMenuKey(int digit);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void ClientFeatureHubMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cSection, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageSilentSi && g_menuPage != kMenuPageBotNames && g_menuPage != kMenuPageBotNameEdit
		&& g_menuPage != kMenuPageParryFlash && g_menuPage != kMenuPageThrowLand)
		return;
	wchar_t buf[192]{};
	if (g_menuPage == kMenuPageSilentSi) {

swprintf_s(buf, 192, UiText(UiId::Text_41862396, L"无声特感补声设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kSilentSiMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kSilentSiMenuItems[i].action) {
	case SilentSiMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::Text_b08abdc8, L"[1] 大幅降低无声特感发生的概率 %s"), onoff(g_optClientSilentSi));
		rowColor = col(g_optClientSilentSi);
		break;
	case SilentSiMenuAction::ToggleProximity:
		swprintf_s(buf, 192, UiText(UiId::Text_6439f545, L"[2] 近距离再次补发提示音 %s"), onoff(g_optClientSilentSiProximity));
		rowColor = col(g_optClientSilentSiProximity);
		break;
	case SilentSiMenuAction::CycleSource:
		swprintf_s(buf, 192, UiText(UiId::Text_6592ddcd, L"[3] 补发音效来源 【%s】"), SilentSiSourceName());
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh;
	switch (kSilentSiMenuItems[i].action) {
	case SilentSiMenuAction::Toggle:
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_8f78b21a, L"    特感出生时以独立声道无条件补发一次提示音。"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_58535746, L"    开启后自动播放一次音效检查。"), MenuHintGap());
		break;
	case SilentSiMenuAction::ToggleProximity:
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::Text_c49176e4, L"    特感进入约 300 码范围时再补发一次，并带方向感；不需要此效果可单独关闭。"), MenuHintGap());
		break;
	case SilentSiMenuAction::CycleSource:
		y = SurfWrapDesign(y, cHint, SilentSiSourceHint(), MenuHintGap());
		break;
	default:
		break;
	}
}
y = SurfWrapDesign(y, RGB(255, 220, 80),
	UiText(UiId::Text_2c23d766, L"    主功能关闭时，本页的其它设置不会产生任何影响。"), MenuHintGap());
footerNav();

	}
	else if (g_menuPage == kMenuPageBotNames) {

swprintf_s(buf, 192, UiText(UiId::Text_69facb04, L"修改人机名字  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_9b00c02b, L"使用方法：进入角色页面从剪贴板应用，或直接使用页面内显示的控制台指令。"), MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_4a822f28, L"只覆盖生还者 BOT 的角色名称；真人占用同一角色时仍显示真人自己的玩家名。"), MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_ed20fcec, L"控制台总开关：skeeto_bot_names 1 或 0。关闭后由游戏或其它 Mod 提供名字。"), MenuHintGap());
for (int i = 0; i < SinglePageMenuItemCount(kBotNamesMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kBotNamesMenuItems[i].action) {
	case BotNamesMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::Text_9c1650df, L"[1] 启用修改人机名字 %s"), onoff(g_optClientBotNames));
		rowColor = col(g_optClientBotNames);
		break;
	case BotNamesMenuAction::OpenEditRole0:
	case BotNamesMenuAction::OpenEditRole1:
	case BotNamesMenuAction::OpenEditRole2:
	case BotNamesMenuAction::OpenEditRole3:
	case BotNamesMenuAction::OpenEditRole4:
	case BotNamesMenuAction::OpenEditRole5:
	case BotNamesMenuAction::OpenEditRole6:
	case BotNamesMenuAction::OpenEditRole7: {
		const int role = (int)kBotNamesMenuItems[i].action - (int)BotNamesMenuAction::OpenEditRole0;
		swprintf_s(buf, 192, UiText(UiId::Text_6930b354, L"[%d] %s 【进入设置】"), digit, kBotNameDefs[role].role);
		break;
	}
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh;
}
y = SurfWrapDesign(y + 4, cHint,
	UiText(UiId::Text_740206ff, L"名字最多 23 个字符，支持中文、英文和空格。未设置时跟随游戏或其它 Mod。"), MenuHintGap());
footerNav();

	}
	else if (g_menuPage == kMenuPageParryFlash) {

const int pages = ParryFlashMenuPageCount();
swprintf_s(buf, 192, UiText(UiId::ScriptParryTitle, L"弹反短闪 (%d/%d)  v%s"),
	g_menuSub + 1, pages, SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::ScriptParryHint,
	L"    成功时短闪白屏（白光开关默认开，时长默认0.2秒，可关闭并在0.1到0.6秒间调节），并播放 sound\\skeeto\\parry\\ 中的一首音效。可固定选择，也可随机播放。支持松散文件和已挂载 VPK，格式为 WAV、MP3。自己开的本地服会把游戏速度降到一成，约 0.6 秒后恢复，大厅本地联机里的其他玩家也会一起变慢；进别人的服务器不改变游戏速度。总开关默认关闭。"), MenuHintGap());
for (int digit = 1; digit <= kMenuItemsPerPage; ++digit) {
	const ParryFlashMenuItem* item = ParryFlashMenuItemAt(g_menuSub, digit);
	if (!item) break;
	if (item->action == ParryFlashMenuAction::CycleSound) {
		wchar_t soundW[96]{};
		if (g_parrySoundSelected[0])
			MultiByteToWideChar(CP_UTF8, 0, ParrySoundMenuDisplayName(), -1, soundW, 96);
		swprintf_s(buf, 192, UiText(item->labelId, item->label),
			soundW[0] ? soundW : UiText(UiId::ScriptParrySoundRandom, L"随机"));
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, cText, buf);
		y += lh;
		continue;
	}
	if (item->action == ParryFlashMenuAction::CycleFlashDuration) {
		swprintf_s(buf, 192, UiText(item->labelId, item->label), g_parryFlashDurationTenths);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, cText, buf);
		y += lh;
		continue;
	}
	bool* value = ParryFlashMenuValue(item->action);
	const bool enabled = value && *value;
	swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, col(enabled), buf);
	y += lh;
}
if (g_parrySoundScanned && g_parrySoundCount <= 0)
	y = SurfWrapDesign(y, cMuted, UiText(UiId::ScriptParrySoundEmpty,
		L"    sound\\skeeto\\parry\\ 里还没有 WAV 或 MP3。"), MenuHintGap());
footerNav(); pageNav(pages);

	}
	else if (g_menuPage == kMenuPageThrowLand) {

swprintf_s(buf, 192, UiText(UiId::ThrowLandTitle, L"投掷物轨迹与落点  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf); rule();
int y = SurfWrapDesign(48, cHint, UiText(UiId::Text_62a83e9f,
	L"    预览燃烧瓶/土制炸弹/胆汁的轨迹与落点；默认按住左键时显示"), MenuHintGap());
y += MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kThrowLandMenuItems); ++i) {
	COLORREF rowColor = cText;
	switch (kThrowLandMenuItems[i].action) {
	case ThrowLandMenuAction::ToggleEnabled:
		swprintf_s(buf, 192, UiText(UiId::Text_e1b9d99e, L"[1] 投掷物落点预览 %s"), onoff(g_optClientThrowLand));
		rowColor = col(g_optClientThrowLand);
		break;
	case ThrowLandMenuAction::CycleStyle:
		swprintf_s(buf, 192, UiText(UiId::ThrowLandStyleRow, L"[2] 轨迹样式 【%s】"), ThrowLandStyleName());
		break;
	case ThrowLandMenuAction::CycleRefreshRate: {
		wchar_t rate[64]{};
		if (g_throwLandHz) swprintf_s(rate, _countof(rate), L"%d Hz", g_throwLandHz);
		else wcsncpy_s(rate, _countof(rate), UiText(UiId::ThrowLandRefreshDefault, L"默认"), _TRUNCATE);
		swprintf_s(buf, _countof(buf), UiText(UiId::ThrowLandRefreshRow, L"[3] 预测刷新频率 【%s】"), rate);
		break;
	}
	case ThrowLandMenuAction::CycleShowMode:
		swprintf_s(buf, _countof(buf), UiText(UiId::ThrowLandShowModeRow, L"[4] 显示模式 【%s】"),
			g_throwLandOnAttack ? UiText(UiId::ThrowLandShowOnAttack, L"按住左键时显示")
			: UiText(UiId::ThrowLandShowWhileHeld, L"手持投掷物时显示"));
		break;
	default:
		buf[0] = L'\0'; rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), i + 1);
	line(y, rowColor, buf); y += MenuDesignLineH();
	if (kThrowLandMenuItems[i].action == ThrowLandMenuAction::CycleStyle)
		y = SurfWrapDesign(y, cMuted, ThrowLandStyleHint(), MenuHintGap());
	if (kThrowLandMenuItems[i].action == ThrowLandMenuAction::CycleRefreshRate)
		y = SurfWrapDesign(y, cHint, UiText(UiId::ThrowLandRefreshHint,
			L"    默认：动态 20 Hz，稳定瞄准约 7 Hz。指定频率对两者均生效，受游戏帧率限制；调高更流畅，也增加碰撞计算开销。"), MenuHintGap());
}
footerNav();

	}

	if (g_menuPage == kMenuPageBotNameEdit) {

if (g_botNameMenuRole < 0 || g_botNameMenuRole >= kBotNameCount) g_botNameMenuRole = 0;
swprintf_s(buf, 192, UiText(UiId::Text_f386ef15, L"修改 %s 的人机名字  v%s"), kBotNameDefs[g_botNameMenuRole].role, SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const wchar_t* current = g_clientBotNames[g_botNameMenuRole][0]
	? g_clientBotNames[g_botNameMenuRole] : UiText(UiId::Text_6f7a0baa, L"跟随原版或其它 Mod");
swprintf_s(buf, 192, UiText(UiId::Text_974fb9b3, L"当前设置：%s"), current);
y = SurfWrapDesign(y, cText, buf, MenuHintGap());
line(y, cText, UiText(UiId::Text_56aad20a, L"[1] 从剪贴板应用新名字")); y += MenuDesignLineH();
line(y, cText, UiText(UiId::Text_8845d13c, L"[2] 恢复该角色默认名字")); y += MenuDesignLineH();
y = SurfWrapDesign(y + 6, RGB(180, 220, 255),
	UiText(UiId::Text_a2bf9333, L"方法一：从剪贴板应用"), MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_73e71ea5, L"    先复制写好的名字，再回到此页按 [1]。只在按键时读取一次剪贴板。"), MenuHintGap());
y = SurfWrapDesign(y + 4, RGB(180, 220, 255),
	UiText(UiId::Text_3b8101ce, L"方法二：使用控制台指令"), MenuHintGap());
swprintf_s(buf, 192, UiText(UiId::Text_9dde028a, L"    skeeto_bot_name_%hs \"新名字\""),
	kBotNameDefs[g_botNameMenuRole].setting);
y = SurfWrapDesign(y, cHint, buf, MenuHintGap());
swprintf_s(buf, 192, UiText(UiId::Text_459035be, L"    恢复原版：skeeto_bot_name_%hs reset"),
	kBotNameDefs[g_botNameMenuRole].setting);
y = SurfWrapDesign(y, cHint, buf, MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_d6446b86, L"支持中文、英文和空格，最多 23 个字符。控制台输入含空格时必须使用双引号。"), MenuHintGap());
y = SurfWrapDesign(y + 4, RGB(255, 220, 80),
	UiText(UiId::Text_5f638137, L"原版队友血条会缓存名字：局内修改后需重新进入或加载一次地图才会更新；Skeeto HUD 会立即更新。"), MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_e9d93fbe, L"名字会保存到设置；关闭总开关仅停止替换，不会删除已保存名字。"), MenuHintGap());
if (g_botNameMenuStatus[0])
	y = SurfWrapDesign(y + 6, RGB(255, 220, 80), g_botNameMenuStatus, MenuHintGap());
footerNav();

	}
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void WorldHudHubMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageWorldHud)) return;
	wchar_t buf[192]{};

const int subN = MenuPageSubCount(kMenuPageWorldHud);
swprintf_s(buf, 192, UiText(UiId::Text_4426d51a, L"世界HUD (%d/%d)  v%s"), g_menuSub + 1, subN, SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
line(48, cHint, UiText(UiId::Text_f2ee01ed, L"人物提示、伤害数字与投掷物轨迹，各功能独立开关。"));
int y = 80;
const int lh = MenuDesignLineH();
for (int row = 0; row < kMenuItemsPerPage; ++row) {
	const WorldHudMenuItem* item = WorldHudMenuItemAt(g_menuSub, row + 1);
	if (!item) break;
	const bool drill = item->targetPage >= 0;
	const wchar_t* name = UiText(item->nameId, item->name);
	const wchar_t* desc = UiText(item->descId, item->desc);
	if (drill) {
		swprintf_s(buf, 192, UiText(UiId::MenuEnterSettingsFmt, L"[%d] %s 【进入设置】"), row + 1, name);
		line(y, cText, buf); y += lh;
		if (item->action == WorldHudMenuAction::OpenPage && item->targetPage == kMenuPageClientDmgNum)
			desc = UiText(UiId::ClientDmgNumEnter, L"    进入设置开/关、数字大小与暴击阈值");
		y = SurfWrapDesign(y, cMuted, desc, MenuHintGap());
	} else {
		const bool enabled = WorldHudMenuItemEnabled(item->action);
		swprintf_s(buf, 192, L"[%d] %s %s", row + 1, name, onoff(enabled));
		line(y, col(enabled), buf); y += lh;
		y = SurfWrapDesign(y, item->action == WorldHudMenuAction::ToggleHideAll
			? RGB(255, 205, 72) : cMuted, desc, MenuHintGap());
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
		static unsigned long s_worldPageTipFont = 0;
		static int s_worldPageTipFontEpoch = 0;
		const unsigned long useFont = MenuOutlineTipFont(&s_worldPageTipFont, &s_worldPageTipFontEpoch);
		const int tipY = MenuSy(g_menuFrameDesignH - MenuFooterReserve() - MenuDesignLineH());
		const int tipX = MenuSx(14);
		const int tipMaxR = MenuSx(MenuFrameDesignW() - 14);
		int tipW = SurfTextWFont(useFont, tip);
		int drawX = tipX;
		if (drawX + tipW > tipMaxR) drawX = tipMaxR - tipW;
		if (drawX < tipX) drawX = tipX;
		SurfTextAt(useFont, drawX, tipY, RGB(255, 56, 56), tip);
	}
}
footerNav();
}

template <class Line, class Rule, class Footer, class OnOff>
void WorldNoticeSettingsPaint(Line line, Rule rule, Footer footer, COLORREF cTitle,
	COLORREF cText, COLORREF cMuted, COLORREF cAdjust, OnOff onoff) {
	const auto route = WorldNoticeMenuTargetForPage(g_menuPage);
	if (!route.item) return;
	line(10, cTitle, UiText(route.item->nameId, route.item->name));
	rule();
	int y = 48;
	y = SurfWrapDesign(y, cMuted, UiText(route.item->descId, route.item->desc), MenuHintGap());
	wchar_t buf[192]{};
	const bool enabled = WorldHudMenuItemEnabled(route.item->action);
	swprintf_s(buf, 192, UiText(UiId::WorldNoticeEnableFmt, L"[1] 显示提示 %s"), onoff(enabled));
	line(y, MenuToggleRgb(enabled), buf);
	const int step = MenuDesignLineH() + 7;
	y += step;
	if (g_menuPage == kMenuPageWorldInteraction) {
		swprintf_s(buf, 192, L"[2] %s [%s]",
			UiText(UiId::InteractionBarStyle, L"进度条样式"), InteractionStyleName(g_worldInteractionStyle));
		line(y, cAdjust, buf);
		footer();
		return;
	}
	for (int digit = 2; digit <= 3; ++digit) {
		const auto badge = WorldNoticeMenuStyleBadge(g_menuPage, digit);
		if (badge == WorldNoticeBadge::Count) break;
		const wchar_t* name = g_menuPage != kMenuPageWorldNoticeCrown
			? UiText(UiId::WorldNoticeStyle, L"图标样式")
			: badge == WorldNoticeBadge::PerfectCrown
				? UiText(UiId::WorldNoticeStylePerfect, L"一枪秒杀图标样式")
				: UiText(UiId::WorldNoticeStyleCrown, L"普通枪杀图标样式");
		const wchar_t* style = (g_worldNoticeTextureStyles & WorldNoticeBadgeBit(badge))
			? UiText(UiId::WorldNoticeStyleTexture, L"贴图")
			: UiText(UiId::WorldNoticeStyleClassic, L"原版绘制");
		swprintf_s(buf, 192, L"[%d] %s 【%s】", digit, name, style);
		line(y, cAdjust, buf);
		y += step;
	}
	footer();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void InfectedHpMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageInfectedHp)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::Text_dc574edb, L"特感血条  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::Text_ff5c57cc, L"受到自己伤害后显示，死亡立即消失"), MenuHintGap());
for (int i = 0; i < SinglePageMenuItemCount(kInfectedHpMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kInfectedHpMenuItems[i].action) {
	case InfectedHpMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::Text_7d584006, L"[1] 显示特感血条 %s"), onoff(g_optClientInfectedHp));
		rowColor = col(g_optClientInfectedHp);
		break;
	case InfectedHpMenuAction::ToggleCompact:
		swprintf_s(buf, 192, UiText(UiId::Text_a7ea8762, L"[2] 简洁模式 %s"), onoff(g_optClientInfectedHpCompact));
		rowColor = col(g_optClientInfectedHpCompact);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh + 4;
	if (kInfectedHpMenuItems[i].action == InfectedHpMenuAction::ToggleCompact)
		y = SurfWrapDesign(y - 4, cMuted, UiText(UiId::Text_2fed61ea, L"    开启后只显示血条，不显示名字和血量数字"), MenuHintGap());
}
footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void StaggerHudMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageStaggerHud)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::Text_731ef2af, L"特感硬直 / 踉跄提示  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::Text_aa843d42, L"跟踪自己刚推击或命中的一个特感，按实际踉跄动画显示在模型侧边。"), MenuHintGap());
for (int i = 0; i < SinglePageMenuItemCount(kStaggerHudMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kStaggerHudMenuItems[i].action) {
	case StaggerHudMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::Text_83cd1191, L"[1] 显示踉跄提示 %s"), onoff(g_optStaggerHud));
		rowColor = col(g_optStaggerHud);
		break;
	case StaggerHudMenuAction::CycleStyle: {
		const wchar_t* styleName = g_staggerHudStyle == 0 ? UiText(UiId::Text_f4446c93, L"黄色竖向进度条")
			: UiText(UiId::Text_6d3f2498, L"倒三角沙漏倒计时");
		swprintf_s(buf, 192, UiText(UiId::Text_14f381a3, L"[2] 显示样式 【%s】"), styleName);
		rowColor = RGB(180, 220, 255);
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
	if (kStaggerHudMenuItems[i].action == StaggerHudMenuAction::CycleStyle) {
		y = SurfWrapDesign(y - 4, cMuted, g_staggerHudStyle == 0
			? UiText(UiId::Text_2a598591, L"    黄色余量从顶部向下收缩，避免遮挡特感模型和血条。")
			: UiText(UiId::Text_975aa751, L"    倒三角沙漏随剩余时间减少填充，中央显示整数秒；最后 1 秒变红。"), MenuHintGap());
	}
}
footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void WorldTankPredictMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageWorldTankPredict)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::TankPredictTitle, L"Tank 行为预测  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::TankPredictPageHint,
	L"跟随 Tank 的世界空间提示。出拳计时是估算，不是命中或安全窗口。Mod 可能误判。"), MenuHintGap());
for (int i = 0; i < SinglePageMenuItemCount(kWorldTankPredictMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kWorldTankPredictMenuItems[i].action) {
	case WorldTankPredictMenuAction::ToggleMaster:
		swprintf_s(buf, 192, UiText(UiId::TankPredictMaster, L"[1] Tank 行为预测 %s"), onoff(g_optWorldTankPredict));
		rowColor = col(g_optWorldTankPredict);
		break;
	case WorldTankPredictMenuAction::ToggleTimer:
		swprintf_s(buf, 192, UiText(UiId::TankPredictTimer, L"[2] 出拳计时 %s"), onoff(g_optWorldTankPredictTimer));
		rowColor = col(g_optWorldTankPredictTimer);
		break;
	case WorldTankPredictMenuAction::ToggleFacing:
		swprintf_s(buf, 192, UiText(UiId::TankPredictFacing, L"[3] 朝向箭头 %s"), onoff(g_optWorldTankPredictFacing));
		rowColor = col(g_optWorldTankPredictFacing);
		break;
	case WorldTankPredictMenuAction::ToggleRange:
		swprintf_s(buf, 192, UiText(UiId::TankPredictRange, L"[4] 攻击范围 %s"), onoff(g_optWorldTankPredictRange));
		rowColor = col(g_optWorldTankPredictRange);
		break;
	case WorldTankPredictMenuAction::ToggleTarget:
		swprintf_s(buf, 192, UiText(UiId::TankPredictTarget, L"[5] 目标连线 %s"), onoff(g_optWorldTankPredictTarget));
		rowColor = col(g_optWorldTankPredictTarget);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh + 4;
	if (kWorldTankPredictMenuItems[i].action == WorldTankPredictMenuAction::ToggleMaster) {
		y = SurfWrapDesign(y - 4, cMuted, UiText(UiId::TankPredictMasterHint,
			L"    打开后由下面四项控制显示。出拳计时按预备时间与出拳间隔之和估算，不是命中或安全窗口；Mod 可能误判；投石时停出拳计时，举石预警屏幕条仍独立；朝向箭头是出拳朝向，不是假仇恨；目标连线使用现有看向目标，与屏幕仇恨面板互补。"), MenuHintGap());
	}
}
footerNav();
}

bool WorldHudPagesMenuKey(int digit);

