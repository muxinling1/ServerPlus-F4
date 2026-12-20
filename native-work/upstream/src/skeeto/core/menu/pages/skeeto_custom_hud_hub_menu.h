#pragma once
#include "settings/skeeto_chapstats_settings.h"
#include "settings/skeeto_hud_gate_settings.h"
#include "hud/satellite/skeeto_hud.h"
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "tab/skeeto_tab_input.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

enum class CustomHudMenuAction : unsigned char {
	ReloadUi,
	ReloadVideoMode,
	ToggleHideAllCustomHud,
	TogglePauseSampling,
	ToggleHudResolutionScale,
	AdjustNudgeStep,
	OpenSettings,
	OpenTabBoard,
	OpenChapterStats,
};
struct CustomHudMenuItem {
	UiId nameId;
	const wchar_t* name;
	UiId descId;
	const wchar_t* desc;
	CustomHudMenuAction action;
	int targetPage;
};
static constexpr int kCustomHudMenuItemsPerPage = kMenuItemsPerPage;
// 自定义 HUD 的名称、说明、动作与目标共用这一顺序表。
static constexpr CustomHudMenuItem kCustomHudMenu[] = {
	{UiId::SktUiReloadName, L"重载所有 SKT UI", UiId::SktUiReloadDesc, L"    重建 Skeeto 字体和界面贴图缓存，游戏内更改显示模式后字体消失时使用。控制台：skeeto_ui_reload", CustomHudMenuAction::ReloadUi, -1},
	{UiId::SktUiVideomodeReloadName, L"重置显示模式并恢复 SKT UI", UiId::SktUiVideomodeReloadDesc, L"    游戏会卡死一段时间然后恢复，可以触发资源重载。控制台：skeeto_ui_videomode_reload", CustomHudMenuAction::ReloadVideoMode, -1},
	{UiId::Text_11db39f1, L"关闭所有 Skeeto 自定义 HUD", UiId::Text_dd7fbe6f, L"    临时隐藏SKT的所有自定义HUD，不改变各 HUD 的开关状态，不影响隐藏原版 HUD；控制台指令：skeeto_hud_toggle", CustomHudMenuAction::ToggleHideAllCustomHud, -1},
	{UiId::PauseSamplingName, L"暂停全部 HUD 与数据采集", UiId::PauseSamplingDesc, L"    自定义 HUD、世界 HUD、统计与命中反馈全部暂停，菜单与准星保留。", CustomHudMenuAction::TogglePauseSampling, -1},
	{UiId::Text_aff809a6, L"HUD 分辨率自适应", UiId::Text_78af987e, L"    全局选项：以 1080p 为 100%，按屏幕高度统一缩放所有屏幕 HUD；保留各 HUD 自己的大小设置", CustomHudMenuAction::ToggleHudResolutionScale, -1},
	{UiId::HudNudgeName, L"HUD 位置调节步长", UiId::HudNudgeDesc, L"    按数字键选中或取消，步长范围 1–8 像素。", CustomHudMenuAction::AdjustNudgeStep, -1},
	{UiId::HudSteamAvatarsName, L"HUD 优先显示 Steam 头像", UiId::HudSteamAvatarsDesc, L"    分别设置 Skeeto 自定义 HUD 和游戏原版血条。", CustomHudMenuAction::OpenSettings, kMenuPageHudSteamAvatars},
	{UiId::OverlayHudEntry, L"叠加层 HUD", UiId::FindAboutOverlay, L"以独立透明叠加层显示弹药、换弹和开火节奏。", CustomHudMenuAction::OpenSettings, kMenuPageOverlayHud},
	{UiId::Text_ed2b25df, L"隐藏原版 HUD", UiId::Text_1cf2ae72, L"    按块藏原版：队友框、武器弹药、雷达/速度/计时", CustomHudMenuAction::OpenSettings, 16},
	{UiId::Text_8a088766, L"隐藏 EMS 脚本 HUD", UiId::Text_e1c5a0b1, L"    藏改版服 EMS 白字（HudScriptedMode）；不含聊天/投票/原版/SKT", CustomHudMenuAction::OpenSettings, 26},
	{UiId::Text_2cdb9a5f, L"队友血条", UiId::Text_76ad9ed6, L"    自己加最多 8 名队友，也可只显示自己。栏位按玩家槽摆放。", CustomHudMenuAction::OpenSettings, 15},
	{UiId::Text_7a00fd89, L"额外的主武器子弹数HUD", UiId::Text_6f3cb134, L"    血条里的弹药还在。这是一套无底框的弹匣/备弹数字，方便挪到准星旁，省得盯屏幕边缘。", CustomHudMenuAction::OpenSettings, 21},
	{UiId::Text_1cea098d, L"额外的药包投掷物 HUD", UiId::Text_79fa01c3, L"    竖排显示自己的投掷物、医疗包/电击器、止痛药/肾上腺素，方便挪到准星附近", CustomHudMenuAction::OpenSettings, kMenuPageItemHud},
	{UiId::Text_4c1705c9, L"被控信息", UiId::Text_3343b3ca, L"    例：Ellis（2）被 Hunter 扑倒，并显示攻击者", CustomHudMenuAction::OpenSettings, 23},
	{UiId::Text_8048d5e0, L"倒地救援", UiId::Text_fee7e889, L"    独立进度条，显示谁在救、救到百分之几", CustomHudMenuAction::OpenSettings, 24},
	{UiId::Text_6710b403, L"击杀统计 HUD", UiId::Text_62af49d9, L"    本地击杀计数，可调位置和显示项", CustomHudMenuAction::OpenSettings, 5},
	{UiId::Text_db47d48d, L"导演压力 HUD", UiId::Text_b917fe6b, L"    压力柱按玩家槽；阶段名与原版导演 HUD 相同（BUILD_UP / SUSTAIN_PEAK / PEAK_FADE / RELAX）", CustomHudMenuAction::OpenSettings, 17},
	{UiId::Text_9f478cd3, L"换弹 / 开火后摇环", UiId::Text_58bd6aaf, L"    紫=换弹进度（闲置换弹也能检测） 青=开火后摇/切枪前摇（喷推/狙推也能检测）。只读取当前武器。", CustomHudMenuAction::OpenSettings, 29},
	{UiId::Text_120fd9e5, L"推击冷却 / 疲劳", UiId::Text_57732c5b, L"    推击惩罚钻石格 + 冷却灯芯；还可推几下到疲劳", CustomHudMenuAction::OpenSettings, 28},
	{UiId::Text_7caa2a18, L"肾上腺素持续", UiId::Text_99e44812, L"    打了肾上腺素才出现：安瓿液面 + 剩余秒数", CustomHudMenuAction::OpenSettings, 27},
	{UiId::Text_89a367f4, L"地面危险持续时间", UiId::Text_794d7096, L"    燃烧瓶、胆汁瓶与 Spitter 酸液的地面剩余时间凭证条", CustomHudMenuAction::OpenSettings, 30},
	{UiId::Text_1f530bec, L"关卡名 / 章节进度", UiId::Text_b5dc54f2, L"    上方战役名与关卡进度，下方章节名；名称缺失时回退原显示", CustomHudMenuAction::OpenSettings, 22},
	{UiId::Text_97ba5d63, L"局内计时器", UiId::Text_8936f5bc, L"    从回合开始计时，可调位置", CustomHudMenuAction::OpenSettings, 14},
	{UiId::Text_f169afc8, L"世界时间", UiId::Text_1528cbc8, L"    显示本机当前时间，可调位置", CustomHudMenuAction::OpenSettings, 12},
	{UiId::Text_a62f70b1, L"速度表", UiId::Text_f9087b76, L"    本地水平速度，可调位置", CustomHudMenuAction::OpenSettings, 13},
	{UiId::Text_9b0e6e51, L"终局救援阶段 HUD", UiId::Text_d3135d70, L"    仅在终局事件开始后显示；记录每个 Tank 节点，并在救援车辆到达事件时结束阶段", CustomHudMenuAction::OpenSettings, 32},
	{UiId::Text_cc5a1b0a, L"坦克 / 尸潮出现提示", UiId::Text_b3a5e68e, L"    坦克或 Director/Panic 尸潮事件出现时弹出约 2 秒，可单独开关并共用位置", CustomHudMenuAction::OpenSettings, 33},
	{UiId::Text_bbaf86d0, L"特感连杀 HUD", UiId::Text_d143b572, L"    默认 8 秒内连续击杀特感；第 3 杀起弹出约 2 秒并显示当前连杀数", CustomHudMenuAction::OpenSettings, 36},
	{UiId::Text_cd5441a1, L"网络参数 HUD", UiId::NetGraphHudHint,
		L"    显示 FPS、Ping、Loss、Choke、Lerp、SV Tick / CL Tick；完整模式另含 IN/OUT、SV（服务器帧率）、VAR（抖动 msec）。",
		CustomHudMenuAction::OpenSettings, kMenuPageNetGraphHud},
	{UiId::Text_b7484dd9, L"内存显示 HUD", UiId::Text_21274482, L"    显示游戏缓存用量、剩余虚拟地址空间和当前客户端实体数", CustomHudMenuAction::OpenSettings, kMenuPageMemoryHud},
	{UiId::Text_2c861b8b, L"简洁版导演 HUD", UiId::Text_19647cf2, L"    阶段名与原版导演 HUD 相同；转阶段弹出或常驻，可在子页切换", CustomHudMenuAction::OpenSettings, kMenuPageDirectorPhaseHud},
	{UiId::Text_8bcd254b, L"队友投掷物提示 HUD", UiId::Text_29b98d07, L"    确认队友的实际投射物及投掷者后显示约 5 秒；传递道具不触发，不依赖 weapon_fire，不扫描实体", CustomHudMenuAction::OpenSettings, kMenuPageThrowNoticeHud},
	{UiId::Text_40a4abe2, L"在场特感与普感数量 HUD", UiId::Text_cf296a7e, L"    显示普通特感、普感与 Smoker 数量，特感总数不含 Tank", CustomHudMenuAction::OpenSettings, kMenuPageSiPresenceHud},
	{UiId::BossPresenceName, L"Tank / Witch 数量 HUD", UiId::BossPresenceDesc, L"    左侧显示存活 Tank，右侧显示客户端同步的存活 Witch，可分别开关。", CustomHudMenuAction::OpenSettings, kMenuPageBossPresenceHud},
	{UiId::Text_7f020204, L"惊扰女巫提示 HUD", UiId::Text_2409db0a, L"    监听 witch_harasser_set，显示玩家名或人机角色名约 4.5 秒；不用 userid，不扫描实体", CustomHudMenuAction::OpenSettings, kMenuPageWitchStartleHud},
	{UiId::Text_2e869c8b, L"Tank 举石预警 HUD", UiId::Text_3282f26d, L"    举石起手就闪，并标出 E砖 / 右键砖 / R砖；砸中或打碎提前灭；默认关", CustomHudMenuAction::OpenSettings, kMenuPageTankRockNotice},
	{UiId::Text_fd83caec, L"特感预警 HUD", UiId::Text_650fc20b, L"    六种特感扁平图标的出生/近身提示；依赖“大幅降低无声特感发生的概率”，可单独调整位置与大小。", CustomHudMenuAction::OpenSettings, kMenuPageSiWarningHud},
	{UiId::Text_da7bd7d8, L"开麦提示 HUD", UiId::Text_53e3626c, L"    有人按麦时在准星附近显示喇叭和真人玩家 ID，无底框；自己按麦也会显示。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageVoiceHud},
	{UiId::Text_469fd89c, L"高爆弹 / 燃烧弹 / 激光 HUD", UiId::Text_70f12f4b, L"    主武器带高爆弹、燃烧弹或激光瞄准器时显示对应图标；特殊弹药打完即消失，激光会一直留着。无底框、无文字。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageUpgradeAmmoHud},
	{UiId::Text_d627b7c0, L"击杀列表 HUD", UiId::Text_f929c287, L"    右上角击杀列表：只显示玩家、特感和女巫，不含普通感染者。开启后会关掉原版红色击杀记录。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageKillFeed},
	{UiId::Text_c150da48, L"队友黑白状态提示HUD", UiId::Text_21743745, L"    队友进入黑白时，屏幕左侧提示约 5 秒。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageMateLast},
	{UiId::Text_6a1dc3d0, L"队友低血量提示HUD", UiId::Text_257675b8, L"    队友血量持续在 39 及以下约 10 秒后提示约 5 秒。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageMateLow},
	{UiId::Text_506eec02, L"关键保护提示HUD", UiId::Text_7b551eb1, L"    队友救起自己或解除自己被控时提示约 5 秒。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageMateSave},
	{UiId::TextInteractHudName, L"互动进度 HUD", UiId::TextInteractHudDesc, L"    自己正在救人、治疗、灌油等互动时，显示互动进度与剩余秒数；可调位置、大小与字号。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageInteractHud},
	{UiId::AmmoGfxEntryName, L"图形化弹药显示 HUD", UiId::AmmoGfxEntryDesc, L"    分段格 / 直线条；与额外弹药数字 HUD 独立。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageAmmoGfxHud},
	{UiId::BwSelfHudEntryName, L"自己二倒黑白提示 HUD", UiId::BwSelfHudEntryDesc, L"    自己处于二倒黑白时，屏幕常驻裂心心电图标记（与世界 HUD 队友标记同款），恢复后消失。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageBwSelfHud},
	{UiId::TabBoardEntryName, L"TAB 计分面板 HUD", UiId::TabBoardEntryDesc, L"    按住 TAB 显示计分面板（最多 32 人，可设）：血量/虚血、倒地/挂边/黑白/被控、主副武器与物品、普感/特感击杀、延迟与头像；对抗分生还者/感染者两组，战役可列出特感。可设单击/双击切换原版计分板。默认关。", CustomHudMenuAction::OpenTabBoard, kMenuPageTabBoard},
	{UiId::ChapStatsEntryName, L"章节结算面板 HUD", UiId::ChapStatsEntryDesc, L"    普通章节过关时冻结本章统计，在过图画面显示：评分总览（可关）、普感 / 特感击杀、爆头、团队贡献，以及可选的特殊操作页；分屏轮播并标出每项最佳。也可按住按键随时查看本章累计。默认关。", CustomHudMenuAction::OpenChapterStats, kMenuPageChapStats},
	{UiId::TankTargetHudEntryName, L"Tank 当前仇恨目标 HUD", UiId::TankTargetHudEntryDesc, L"    显示 Tank 当前仇恨目标；目标是自己时用红色提醒。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageTankTargetHud},
	{UiId::DamageSourceHudEntryName, L"伤害来源 HUD", UiId::DamageSourceHudEntryDesc, L"    自己受伤时显示来源和伤害量；默认只显示队友造成的伤害，也可切换为全部来源。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageDamageSourceHud},
	{UiId::FriendlyFireHudEntryName, L"黑枪伤害提示 HUD", UiId::FriendlyFireHudEntryDesc, L"    显示自己或全队造成的误伤，排除自己受到的伤害。短时间内同一人对同一队友的伤害会合并。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageFriendlyFireHud},
	{UiId::SiAggroHudEntryName, L"特感仇恨显示", UiId::SiAggroHudEntryDesc, L"    列出当前仇恨指向自己的特感（Smoker、Hunter 等，不含 Tank）；有特感仇恨自己时以红色提示。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageSiAggroHud},
	{UiId::WitchRageHudEntryName, L"坐妹惊扰度 HUD", UiId::WitchRageHudEntryDesc, L"    显示坐妹惊扰度，可选再显示一条游荡怒气细条；数值无变化约 2 秒后隐藏。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageWitchRageHud},
	{UiId::BossDmgBoardEntryName, L"Boss 伤害排行 HUD", UiId::BossDmgBoardEntryDesc, L"    Tank 或 Witch 死亡后，显示 10 秒内各生还者对该次战斗的伤害排行（前 8 名）。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageBossDmgBoardHud},
	{UiId::IgniteHudEntryName, L"Boss 点燃提示 HUD", UiId::IgniteHudEntryDesc, L"    Witch 或 Tank 被点燃时，短暂提示是谁点的火。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageIgniteHud},
	{UiId::WitchHpHudEntryName, L"Witch 血量 HUD", UiId::WitchHpHudEntryDesc, L"    Witch 受伤时在屏幕显示估算血条（读生还者对 Witch 的检查点伤害累计，客户端无 Witch m_iHealth）；无变化约 2 秒后隐藏。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageWitchHpHud},
	{UiId::LaserRoundNoticeName, L"红点局提示", UiId::LaserRoundNoticeDesc, L"    本章节首次确认可拾取的激光瞄准器时提示 10 秒，可延后提示。只检查客户端已同步的实体，不读地图物资表，也不开物资雷达。可调位置与大小。默认关。", CustomHudMenuAction::OpenSettings, kMenuPageLaserRoundNotice},
};
static constexpr int CustomHudMenuItemCount() {
	return static_cast<int>(sizeof(kCustomHudMenu) / sizeof(kCustomHudMenu[0]));
}
static constexpr int CustomHudMenuPageCount() {
	return (CustomHudMenuItemCount() + kMenuItemsPerPage - 1) / kMenuItemsPerPage;
}
static_assert(kCustomHudMenu[2].action == CustomHudMenuAction::ToggleHideAllCustomHud
	&& kCustomHudMenu[3].action == CustomHudMenuAction::TogglePauseSampling
	&& kCustomHudMenu[4].action == CustomHudMenuAction::ToggleHudResolutionScale,
	"custom HUD controls must keep hide, pause, and scaling in the approved order");

// Numbered page order and keyboard destination share these entries. The text
// resources retain their existing numeric prefix; MenuRenumberItem replaces it
// from the current slot so moving an entry does not leave a stale number behind.


struct HudSuiteMenuItem {
	UiId id;
	const wchar_t* text;
	int targetPage;
	int part;
};
static constexpr HudSuiteMenuItem kHudSuites[] = {
	{UiId::SignalName, L"SIGNAL HUD套件", kMenuPageSignal, -1},
	{UiId::DeadPrintName, L"DEAD PRINT HUD套件", kMenuPageDeadPrint, -1},
	{UiId::OrbitName, L"ORBIT HUD套件", kMenuPageOrbit, -1},
	{UiId::KoiName, L"KOI HUD套件", kMenuPageKoi, -1},
};
static constexpr HudSuiteMenuItem kOrbitMenu[] = {
	{UiId::OrbitMaster, L"启用 ORBIT", -1, -1},
	{UiId::OrbitParts, L"ORBIT 组件", kMenuPageOrbitParts, -1},
	{UiId::HudSuiteSelfOnly, L"仅显示自己（隐藏队友栏）", -1, SigSelfOnly},
};
static constexpr HudSuiteMenuItem kKoiMenu[] = {
	{UiId::KoiMaster, L"启用 KOI", -1, -1},
	{UiId::KoiParts, L"KOI 组件", kMenuPageKoiParts, -1},
	{UiId::HudSuiteSelfOnly, L"仅显示自己（隐藏队友栏）", -1, SigSelfOnly},
};
static constexpr HudSuiteMenuItem kDeadPrintMenu[] = {
	{UiId::DeadPrintMaster, L"启用 DEAD PRINT", -1, -1},
	{UiId::DeadPrintParts, L"DEAD PRINT 组件", kMenuPageDeadPrintParts, -1},
	{UiId::HudSuiteSelfOnly, L"仅显示自己（隐藏队友栏）", -1, SigSelfOnly},
};
static constexpr HudSuiteMenuItem kSignalMenu[] = {
	{UiId::SignalMaster, L"启用 SIGNAL", -1, -1},
	{UiId::SignalParts, L"SIGNAL 组件", kMenuPageSignalParts, -1},
	{UiId::HudSuiteSelfOnly, L"仅显示自己（隐藏队友栏）", -1, SigSelfOnly},
};
static constexpr HudSuiteMenuItem kSignalParts[] = {
	{UiId::SignalPart1, L"击杀统计 · 前五类", -1, SigKills},
	{UiId::SignalPart2, L"导演强度与阶段", -1, SigDirector},
	{UiId::SignalPart3, L"内存 · 简洁", -1, SigMemory},
	{UiId::SignalPart4, L"网络参数 · 简洁", -1, SigNetwork},
	{UiId::SignalPart5, L"世界时间", -1, SigTime},
	{UiId::SignalPart6, L"击杀列表", -1, SigFeed},
	{UiId::SignalPart7, L"弹药弧", -1, SigAmmo},
	{UiId::SignalPart8, L"击杀广播", -1, SigAnnouncement},
	{UiId::SignalPart9, L"套件准星", -1, SigReticle},
};
static_assert(_countof(kSignalParts) == SigSelfOnly && _countof(kSignalParts) <= kMenuItemsPerPage);
struct HudSuitePage {
	const HudSuiteMenuItem* items;
	int count, parent;
	HudSuite suite = HudSuite::Off;
};
inline HudSuitePage HudSuiteLookup(int page) {
	switch (page) {
	case kMenuPageHudSuites: return {kHudSuites,_countof(kHudSuites),kMenuPageRoot};
	case kMenuPageOrbit: return {kOrbitMenu,_countof(kOrbitMenu),kMenuPageHudSuites,HudSuite::Orbit};
	case kMenuPageOrbitParts: return {kSignalParts,_countof(kSignalParts),kMenuPageOrbit,HudSuite::Orbit};
	case kMenuPageKoi: return {kKoiMenu,_countof(kKoiMenu),kMenuPageHudSuites,HudSuite::Koi};
	case kMenuPageKoiParts: return {kSignalParts,_countof(kSignalParts),kMenuPageKoi,HudSuite::Koi};
	case kMenuPageDeadPrint: return {kDeadPrintMenu,_countof(kDeadPrintMenu),kMenuPageHudSuites,HudSuite::DeadPrint};
	case kMenuPageDeadPrintParts: return {kSignalParts,_countof(kSignalParts),kMenuPageDeadPrint,HudSuite::DeadPrint};
	case kMenuPageSignal: return {kSignalMenu,_countof(kSignalMenu),kMenuPageHudSuites,HudSuite::Signal};
	case kMenuPageSignalParts: return {kSignalParts,_countof(kSignalParts),kMenuPageSignal,HudSuite::Signal};
	default: return {};
	}
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void HudSuiteMenuPaint(Line line, Rule rule, Footer footerNav, COLORREF title, COLORREF text,
	COLORREF muted, OnOff onoff, Col col) {
	const auto page = HudSuiteLookup(g_menuPage);
	line(10,title,g_menuPage == kMenuPageHudSuites ? UiText(UiId::HudSuitesTitle,L"HUD套件")
		: g_menuPage == kMenuPageOrbit ? UiText(UiId::OrbitName,L"ORBIT HUD套件")
		: g_menuPage == kMenuPageOrbitParts ? UiText(UiId::OrbitParts,L"ORBIT 组件")
		: g_menuPage == kMenuPageKoi ? UiText(UiId::KoiName,L"KOI HUD套件")
		: g_menuPage == kMenuPageKoiParts ? UiText(UiId::KoiParts,L"KOI 组件")
		: g_menuPage == kMenuPageDeadPrint ? UiText(UiId::DeadPrintName,L"DEAD PRINT HUD套件")
		: g_menuPage == kMenuPageDeadPrintParts ? UiText(UiId::DeadPrintParts,L"DEAD PRINT 组件")
		: g_menuPage == kMenuPageSignal ? UiText(UiId::SignalName,L"SIGNAL HUD套件")
		: UiText(UiId::SignalParts,L"SIGNAL 组件"));
	rule();
	int y = 48;
	for (int i=0; i<page.count; ++i) {
		const auto& item = page.items[i];
		wchar_t buf[128]{};
		const auto name = UiText(item.id,item.text);
		if (item.targetPage >= 0) {
			swprintf_s(buf,UiText(UiId::MenuEnterSettingsFmt,L"[%d] %s 【进入设置】"),i+1,name);
			line(y,text,buf);
		} else {
			const bool active = item.part < 0 ? page.suite == g_hudSuite
				: (HudSuiteMask(page.suite) & (1 << item.part)) != 0;
			swprintf_s(buf,L"[%d] %s %s",i+1,name,onoff(active));
			line(y,col(active),buf);
		}
		y += MenuDesignLineH();
	}
	if (g_menuPage == kMenuPageOrbit)
		SurfWrapDesign(y,muted,UiText(UiId::OrbitDesc,L"    轨道：顶部生命弧，左下弹药仪表，右侧队伍。套件互斥，分别保存组件设置。"),MenuHintGap());
	if (g_menuPage == kMenuPageKoi)
		SurfWrapDesign(y,muted,UiText(UiId::KoiDesc,L"    锦鲤：左上水纹显示血量，右侧朱红签标记装备，队友在底部横排。套件互斥，分别保存组件设置。"),MenuHintGap());
	if (g_menuPage == kMenuPageDeadPrint)
		SurfWrapDesign(y,muted,UiText(UiId::DeadPrintDesc,L"    末日铅印：上方横排队友，下方蛾纹两侧显示血量与弹药，右下角为装备手牌。套件互斥，分别保存组件设置。"),MenuHintGap());
	if (page.items == kSignalParts)
		SurfWrapDesign(y,muted,UiText(UiId::SignalPartsHint,L"    右上角击杀列表和底部个人击杀广播可分别开关。"),MenuHintGap());
	if (g_menuPage == kMenuPageSignal)
		SurfWrapDesign(y,muted,UiText(UiId::SignalDesc,L"    生还者视角下接管血条、武器栏、关卡、计时、速度、特感计数和击杀广播。关闭后恢复原设置。"),MenuHintGap());
	footerNav();
}

struct HudSteamAvatarMenuItem {
	UiId id;
	const wchar_t* text;
	bool* enabled;
};
static constexpr HudSteamAvatarMenuItem kHudSteamAvatarMenuItems[] = {
	{UiId::HudSteamAvatarsCustom, L"[1] Skeeto 自定义 HUD 优先显示 Steam 头像 %s", &g_optHudSteamAvatars},
	{UiId::HudSteamAvatarsStock, L"[2] 原版生还者血条优先显示 Steam 头像 %s", &g_optStockHudSteamAvatars},
};

bool CustomHudHubMenuKey(int digit);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void HudSteamAvatarMenuPaint(Line line, Rule rule, Footer footerNav, COLORREF cTitle,
	COLORREF cMuted, OnOff onoff, Col col) {
	line(10, cTitle, UiText(UiId::HudSteamAvatarsName, L"HUD 优先显示 Steam 头像"));
	rule();
	int y = 48;
	for (const auto& item : kHudSteamAvatarMenuItems) {
		wchar_t buf[192]{};
		swprintf_s(buf, _countof(buf), UiText(item.id, item.text), onoff(*item.enabled));
		line(y, col(*item.enabled), buf);
		y += MenuDesignLineH();
	}
	SurfWrapDesign(y, cMuted, UiText(UiId::HudSteamAvatarsFallback,
		L"    机器人或 Steam 头像未加载时仍显示角色头像。"), MenuHintGap());
	footerNav();
}

void MenuNoteBottom(int designY);
unsigned long MenuOutlineTipFont(unsigned long* slot, int* epoch);
extern DWORD g_sktUiReloadNoticeUntil;
extern bool g_sktUiReloadRequest;
extern bool g_sktUiVideoRequest;
extern bool g_optHideAllCustomHud;
extern int g_hudResolutionScalePct;
void HudRefreshResolutionScale();

template <class Line, class Rule, class Footer, class OnOff, class Col>
void CustomHudHubMenuPaint(Line line, Rule rule, Footer footerNav, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cHudOff, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageCustomHudHub) return;
	wchar_t buf[192]{};

	const int subN = MenuPageSubCount(kMenuPageCustomHudHub);
swprintf_s(buf, 192, UiText(UiId::Text_11a743ec, L"战斗信息可视化 (%d/%d)  v%s"), g_menuSub + 1, subN, SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_5fcdbe1a, L"此页内容并非屏幕叠加层，是在游戏HUD层绘制的，相比于原版HUD，会有更多的自由性和信息"), 10);
y = SurfWrapDesign(y, cHudOff, UiText(UiId::Text_5e73194c, L"在子页关掉某项后，须关闭菜单该项才会从画面消失"), 10);

const int kCount = CustomHudMenuItemCount();
const int perSub = kCustomHudMenuItemsPerPage;
const int start = g_menuSub * perSub;
const int end = (start + perSub < kCount) ? (start + perSub) : kCount;
for (int i = start; i < end; ++i) {
	const CustomHudMenuItem& item = kCustomHudMenu[i];
	const wchar_t* name = UiText(item.nameId, item.name);
	const wchar_t* desc = UiText(item.descId, item.desc);
	switch (item.action) {
	case CustomHudMenuAction::ReloadUi: {
		const bool reloaded = g_sktUiReloadNoticeUntil
			&& (LONG)(GetTickCount() - g_sktUiReloadNoticeUntil) < 0;
		if (reloaded)
			swprintf_s(buf, 192, UiText(UiId::SktUiReloadRow, L"[%d] %s  【已重载】"), i - start + 1, name);
		else
			swprintf_s(buf, 192, L"[%d] %s", i - start + 1, name);
		line(y, reloaded ? RGB(120, 220, 140) : cText, buf);
		break;
	}
	case CustomHudMenuAction::ReloadVideoMode:
		swprintf_s(buf, 192, L"[%d] %s", i - start + 1, name);
		line(y, cText, buf);
		break;
	case CustomHudMenuAction::ToggleHideAllCustomHud:
		swprintf_s(buf, 192, L"[%d] %s %s", i - start + 1, name, onoff(g_optHideAllCustomHud));
		line(y, col(g_optHideAllCustomHud), buf);
		break;
	case CustomHudMenuAction::TogglePauseSampling:
		swprintf_s(buf, 192, L"[%d] %s %s", i - start + 1, name, onoff(g_optPauseSampling));
		line(y, col(g_optPauseSampling), buf);
		break;
	case CustomHudMenuAction::ToggleHudResolutionScale:
		swprintf_s(buf, 192, L"[%d] %s %s 【%d%%】", i - start + 1, name,
			onoff(g_optHudResolutionScale), g_optHudResolutionScale ? g_hudResolutionScalePct : 100);
		line(y, col(g_optHudResolutionScale), buf);
		break;
	case CustomHudMenuAction::AdjustNudgeStep:
		swprintf_s(buf, L"[%d] %s 【%d px】", i - start + 1, name, g_hudNudgeStep);
		line(y, MenuChoiceLabel(buf, _countof(buf), i - start + 1, cAdjust), buf);
		break;
	case CustomHudMenuAction::OpenTabBoard:
		swprintf_s(buf, 192, UiText(UiId::TabBoardEntryFmt, L"[%d] %s 【进入设置】 %s"), i - start + 1, name,
			onoff(TabBoardEnabled()));
		line(y, cText, buf);
		break;
	case CustomHudMenuAction::OpenChapterStats:
		swprintf_s(buf, 192, UiText(UiId::TabBoardEntryFmt, L"[%d] %s 【进入设置】 %s"), i - start + 1, name,
			onoff(g_chapStatsSettings.enabled));
		line(y, cText, buf);
		break;
	case CustomHudMenuAction::OpenSettings:
		swprintf_s(buf, 192, UiText(UiId::MenuEnterSettingsFmt, L"[%d] %s 【进入设置】"), i - start + 1, name);
		line(y, cText, buf);
		break;
	default:
		buf[0] = L'\0';
		break;
	}
	y += MenuDesignLineH();
	y = SurfWrapDesign(y, cMuted, desc, MenuHintGap());

}
// 醒目翻页提示：大红略大字。字体只创建一次，禁止每帧 SurfEnsureFont（会刷爆 CreateFont > CUtlRBTree overflow）。
if (subN > 1) {
	MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
	if (!g_menuLayoutDry) {
		wchar_t tip[96]{};
		if (g_menuSub <= 0)
			wcsncpy(tip, UiText(UiId::Text_b825dd88, L"→ 下一页（→键）"), 95);
		else if (g_menuSub >= subN - 1)
			wcsncpy(tip, UiText(UiId::Text_465c2dbc, L"← 上一页（←键）"), 95);
		else
			wcsncpy(tip, UiText(UiId::Text_bf89c110, L"← 上一页（←键）   → 下一页（→键）"), 95);
		tip[95] = 0;
		static unsigned long s_tipFont = 0;
		static int s_tipFontEpoch = 0;
		const unsigned long useFont = MenuOutlineTipFont(&s_tipFont, &s_tipFontEpoch);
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
