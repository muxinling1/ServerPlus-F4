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

#include "clientux/system/skeeto_no_corpse.h"
#include "clientux/system/skeeto_hold_to_fire.h"
enum class SkeetoScriptMenuAction : unsigned char {
	ToggleLowHealthCue,
	ToggleHealFade,
	ToggleEmptyMagSound,
	ToggleLowAmmoSound,
	ToggleShellImpact,
	ToggleClankReload,
	OpenHoldSemi,
	OpenShotgunReload,
	OpenViewRoll,
	OpenDissolve,
	OpenAcidOutline,
	OpenTongueCut,
	OpenLastMusic,
	OpenTpsAim,
	OpenCampaignCompletion,
	OpenBackItems,
	ToggleIncapRoll,
	ToggleLadderStep,
	ToggleJockeyLeap,
	ToggleScorch,
	ToggleGunReverb,
	OpenParry,
	OpenSupplyScan,
	OpenAlarmCarGlow,
	OpenClientPerf,
	OpenFpb,
};
struct SkeetoScriptMenuItem {
	UiId labelId;
	const wchar_t* label;
	SkeetoScriptMenuAction action;
	int targetPage;
};
// English labels use the mod name after ，即. Keep the row number, settings marker and format arguments.
static constexpr SkeetoScriptMenuItem kSkeetoScriptMenuItems[] = {
	{UiId::Text_cff3a6c6, L"[1] 低血量红屏提示，即Low Health Visual Cue %s", SkeetoScriptMenuAction::ToggleLowHealthCue, -1},
	{UiId::Text_7f0aa63f, L"[2] 吃药绿屏提示，即Healing Green Fade Effect %s", SkeetoScriptMenuAction::ToggleHealFade, -1},
	{UiId::Text_e900b7d0, L"[3] 空仓射击提示音，即Empty Magazine Sound Cue %s", SkeetoScriptMenuAction::ToggleEmptyMagSound, -1},
	{UiId::Text_cc74dbf1, L"[4] 低弹药射击提示音，即Low Ammo Sound Cue %s", SkeetoScriptMenuAction::ToggleLowAmmoSound, -1},
	{UiId::Text_a6c06d8b, L"[5] 弹壳落地音效，即Shell Impact Sounds %s", SkeetoScriptMenuAction::ToggleShellImpact, -1},
	{UiId::Text_d5a4a145, L"[6] 换弹弹匣落地音，即Clank! %s", SkeetoScriptMenuAction::ToggleClankReload, -1},
	{UiId::TextHoldSemiFire, L"[7] 半自动武器按住连发，即Automatic Guns 【进入设置】 %s", SkeetoScriptMenuAction::OpenHoldSemi, kMenuPageHoldSemiSetup},
	{UiId::TextShotgunReload, L"[8] 霰弹枪自动换弹，即Shotgun Auto Reload 【进入设置】 %s", SkeetoScriptMenuAction::OpenShotgunReload, kMenuPageShotgunReload},
	{UiId::Text_efbf530a, L"[9] 视角倾斜，即Black Mesa View Tilt 【进入设置】 %s", SkeetoScriptMenuAction::OpenViewRoll, kMenuPageViewRollSetup},
	{UiId::DissolveEntry, L"[1] 感染者尸体粒子消散，即Dissolve Infected 【进入设置】 %s", SkeetoScriptMenuAction::OpenDissolve, kMenuPageDissolveSetup},
	{UiId::AcidOutlineEntry, L"[2] 口水酸液范围估算轮廓，即Spitter Acid Range Outline 【进入设置】 %s", SkeetoScriptMenuAction::OpenAcidOutline, kMenuPageAcidOutlineSetup},
	{UiId::TongueCutEntry, L"[3] 砍舌提示 HUD，即Tongue Cut Trainer 【进入设置】 %s", SkeetoScriptMenuAction::OpenTongueCut, kMenuPageTongueCutHud},
	{UiId::LastMusicEntry, L"[4] 检测到场上只剩一人自动播放雨爱 【进入设置】", SkeetoScriptMenuAction::OpenLastMusic, kMenuPageLastMusic},
	{UiId::TpsAimEntry, L"[5] 第三人称弹道修正，即Third Person Aim Fix 【进入设置】", SkeetoScriptMenuAction::OpenTpsAim, kMenuPageTpsAim},
	{UiId::ProgressMenuName, L"[6] 战役完成度显示，即Campaign Completion Display 【进入设置】", SkeetoScriptMenuAction::OpenCampaignCompletion, kMenuPageRouteProgressHud},
	{UiId::HideBackItems, L"[7] 隐藏角色挂载模型，即Hide items on the back 【进入设置】", SkeetoScriptMenuAction::OpenBackItems, kMenuPageBackItems},
	{UiId::ScriptIncapRoll, L"[8] 倒地视角倾斜，即Accurate View Roll on Incap %s", SkeetoScriptMenuAction::ToggleIncapRoll, -1},
	{UiId::ScriptLadderStep, L"[9] 第一人称爬梯脚步，即First Person Ladder Steps %s", SkeetoScriptMenuAction::ToggleLadderStep, -1},
	{UiId::ScriptJockeyLeap, L"[1] Jockey 起跳提示音，即Jockey Leap Audio Cue %s", SkeetoScriptMenuAction::ToggleJockeyLeap, -1},
	{UiId::ScorchDecals, L"[2] 燃烧瓶地面焦痕，即Molotov Scorch Marks %s", SkeetoScriptMenuAction::ToggleScorch, -1},
	{UiId::ScriptGunReverb, L"[3] 枪声房间混响，即Dynamic Gun Reverb %s", SkeetoScriptMenuAction::ToggleGunReverb, -1},
	{UiId::ScriptParryEntry, L"[4] 弹反短闪，即PARRY 【进入设置】", SkeetoScriptMenuAction::OpenParry, kMenuPageParryFlash},
	{UiId::SupplyScanEntry, L"[5] 物资扫描，即Survivor Sense 【进入设置】", SkeetoScriptMenuAction::OpenSupplyScan, kMenuPageSupplyScan},
	{UiId::AlarmCarGlowEntry, L"[6] 警报车武装描边，即Alarm Car Glow 【进入设置】", SkeetoScriptMenuAction::OpenAlarmCarGlow, kMenuPageAlarmCarGlow},
	{UiId::ClientPerfEntry, L"[7] 客户端性能预设，即Client Perf Presets 【进入设置】", SkeetoScriptMenuAction::OpenClientPerf, kMenuPageClientPerf},
	{UiId::FpbEntry, L"[8] 更好的第一人称身体，即Lux's Survivor Legs script(Advanced) 【进入设置】", SkeetoScriptMenuAction::OpenFpb, kMenuPageFpb},
};
static constexpr int SkeetoScriptMenuItemCount() {
	return static_cast<int>(sizeof(kSkeetoScriptMenuItems) / sizeof(kSkeetoScriptMenuItems[0]));
}
static constexpr int SkeetoScriptMenuPageCount() {
	return (SkeetoScriptMenuItemCount() + kMenuItemsPerPage - 1) / kMenuItemsPerPage;
}
static constexpr bool SkeetoScriptMenuItemsValid() {
	for (int i = 0; i < SkeetoScriptMenuItemCount(); ++i) {
		const SkeetoScriptMenuItem& item = kSkeetoScriptMenuItems[i];
		const bool opensPage = item.action == SkeetoScriptMenuAction::OpenHoldSemi
			|| item.action == SkeetoScriptMenuAction::OpenShotgunReload
			|| item.action == SkeetoScriptMenuAction::OpenViewRoll
			|| item.action == SkeetoScriptMenuAction::OpenDissolve
			|| item.action == SkeetoScriptMenuAction::OpenAcidOutline
			|| item.action == SkeetoScriptMenuAction::OpenTongueCut
			|| item.action == SkeetoScriptMenuAction::OpenLastMusic
			|| item.action == SkeetoScriptMenuAction::OpenTpsAim
			|| item.action == SkeetoScriptMenuAction::OpenCampaignCompletion
			|| item.action == SkeetoScriptMenuAction::OpenBackItems
			|| item.action == SkeetoScriptMenuAction::OpenParry
			|| item.action == SkeetoScriptMenuAction::OpenSupplyScan
			|| item.action == SkeetoScriptMenuAction::OpenAlarmCarGlow
			|| item.action == SkeetoScriptMenuAction::OpenClientPerf
			|| item.action == SkeetoScriptMenuAction::OpenFpb;
		if (opensPage != (item.targetPage >= 0)) return false;
	}
	return SkeetoScriptMenuItemCount() == 26 && SkeetoScriptMenuPageCount() == 3
		&& kSkeetoScriptMenuItems[0].action == SkeetoScriptMenuAction::ToggleLowHealthCue
		&& kSkeetoScriptMenuItems[1].action == SkeetoScriptMenuAction::ToggleHealFade
		&& kSkeetoScriptMenuItems[2].action == SkeetoScriptMenuAction::ToggleEmptyMagSound
		&& kSkeetoScriptMenuItems[3].action == SkeetoScriptMenuAction::ToggleLowAmmoSound
		&& kSkeetoScriptMenuItems[4].action == SkeetoScriptMenuAction::ToggleShellImpact
		&& kSkeetoScriptMenuItems[5].action == SkeetoScriptMenuAction::ToggleClankReload
		&& kSkeetoScriptMenuItems[6].action == SkeetoScriptMenuAction::OpenHoldSemi
		&& kSkeetoScriptMenuItems[7].action == SkeetoScriptMenuAction::OpenShotgunReload
		&& kSkeetoScriptMenuItems[8].action == SkeetoScriptMenuAction::OpenViewRoll
		&& kSkeetoScriptMenuItems[9].action == SkeetoScriptMenuAction::OpenDissolve
		&& kSkeetoScriptMenuItems[10].action == SkeetoScriptMenuAction::OpenAcidOutline
		&& kSkeetoScriptMenuItems[11].action == SkeetoScriptMenuAction::OpenTongueCut
		&& kSkeetoScriptMenuItems[12].action == SkeetoScriptMenuAction::OpenLastMusic
		&& kSkeetoScriptMenuItems[13].action == SkeetoScriptMenuAction::OpenTpsAim
		&& kSkeetoScriptMenuItems[14].action == SkeetoScriptMenuAction::OpenCampaignCompletion
		&& kSkeetoScriptMenuItems[15].action == SkeetoScriptMenuAction::OpenBackItems
		&& kSkeetoScriptMenuItems[16].action == SkeetoScriptMenuAction::ToggleIncapRoll
		&& kSkeetoScriptMenuItems[17].action == SkeetoScriptMenuAction::ToggleLadderStep
		&& kSkeetoScriptMenuItems[21].action == SkeetoScriptMenuAction::OpenParry
		&& kSkeetoScriptMenuItems[22].action == SkeetoScriptMenuAction::OpenSupplyScan
		&& kSkeetoScriptMenuItems[23].action == SkeetoScriptMenuAction::OpenAlarmCarGlow
		&& kSkeetoScriptMenuItems[24].action == SkeetoScriptMenuAction::OpenClientPerf
		&& kSkeetoScriptMenuItems[25].action == SkeetoScriptMenuAction::OpenFpb;
}
static_assert(SkeetoScriptMenuItemsValid(), "SkeetoScript menu order, targets, or pagination need review");
static const SkeetoScriptMenuItem* SkeetoScriptMenuItemAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index >= 0 && index < SkeetoScriptMenuItemCount() ? &kSkeetoScriptMenuItems[index] : nullptr;
}
static const wchar_t* SkeetoScriptMenuLabel(int subpage, int digit) {
	const SkeetoScriptMenuItem* item = SkeetoScriptMenuItemAt(subpage, digit);
	return item ? UiText(item->labelId, item->label) : L"";
}



bool SkeetoScriptHubMenuKey(int digit);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void SkeetoScriptHubMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust,
	OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageSkeetoScript) return;
	wchar_t buf[192]{};
	const int subN = MenuPageSubCount(kMenuPageSkeetoScript);
swprintf_s(buf, 192, UiText(UiId::ScriptPageTitle, L"Vscript功能客户端化 (%d/%d)  v%s"),
	g_menuSub + 1, subN, SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
if (g_menuSub == 1) {
	swprintf_s(buf, 192, SkeetoScriptMenuLabel(1, 1), onoff(DissAnyWanted()));
	MenuRenumberItem(buf, _countof(buf), 1);
	line(y, cText, buf);
	y += lh;
	y = SurfWrapDesign(y, cHint,
		UiText(UiId::DissolveHintClient, L"    纯客户端效果，联机服务器内也会生效。可分别开关特感/Tank 与普感/Witch。"), MenuHintGap());
	swprintf_s(buf, 192, SkeetoScriptMenuLabel(1, 2), onoff(g_optClientAcidOutline));
	MenuRenumberItem(buf, _countof(buf), 2);
	line(y, cText, buf);
	y += lh;
	y = SurfWrapDesign(y, cHint,
		UiText(UiId::AcidOutlineHint, L"    纯客户端：按 insect_swarm 火焰节点估算地面范围（不改伤害）。与「酸液残留」倒计时独立。"), MenuHintGap());
	if (ClientUxDissolveBackendFailed())
		y = SurfWrapDesign(y, cMuted,
			UiText(UiId::DissolveHintBackend, L"    当前游戏版本没能打开客户端溶解接口。开关会保留，但不会生成效果。"), MenuHintGap());
	swprintf_s(buf, 192, SkeetoScriptMenuLabel(1, 3), onoff(g_optClientTongueCutHud));
	MenuRenumberItem(buf, _countof(buf), 3);
	line(y, cText, buf);
	y += lh;
	y = SurfWrapDesign(y, cHint,
		UiText(UiId::TongueCutHint, L"    Smoker 舌头锁定自己时提示时机：手持小刀/砍刀/消防斧/武士刀/撬棍提示「砍！」，其它武器提示「躲！」。"), MenuHintGap());
	wcsncpy_s(buf, _countof(buf), SkeetoScriptMenuLabel(1, 4), _TRUNCATE);
	MenuRenumberItem(buf, _countof(buf), 4);
	line(y, cText, buf); y += lh;
	wcsncpy_s(buf, _countof(buf), SkeetoScriptMenuLabel(1, 5), _TRUNCATE);
	MenuRenumberItem(buf, _countof(buf), 5);
	line(y, cText, buf); y += lh;
	wcsncpy_s(buf, _countof(buf), SkeetoScriptMenuLabel(1, 6), _TRUNCATE);
	MenuRenumberItem(buf, _countof(buf), 6);
	line(y, cText, buf); y += lh;
	y = SurfWrapDesign(y, cHint, UiText(UiId::ProgressMenuDesc,
		L"    按参考路线估算个人路程，25 / 50 / 75 / 90% 各提示一次，显示 5 秒。可单独关闭提示音。"), MenuHintGap());
	wcsncpy_s(buf, _countof(buf), SkeetoScriptMenuLabel(1, 7), _TRUNCATE);
	MenuRenumberItem(buf, _countof(buf), 7);
	line(y, cText, buf); y += lh;
	swprintf_s(buf, 192, SkeetoScriptMenuLabel(1, 8), onoff(g_optIncapRoll));
	MenuRenumberItem(buf, _countof(buf), 8);
	line(y, col(g_optIncapRoll), buf); y += lh;
	y = SurfWrapDesign(y, cHint, UiText(UiId::ScriptIncapRollHint,
		L"    修正玩家倒地时不正确的摄像机视角以符合实际情况。"), MenuHintGap());
	swprintf_s(buf, 192, SkeetoScriptMenuLabel(1, 9), onoff(g_optLadderStep));
	MenuRenumberItem(buf, _countof(buf), 9);
	line(y, col(g_optLadderStep), buf); y += lh;
} else if (g_menuSub > 1) {
	for (int digit = 1; digit <= kMenuItemsPerPage; ++digit) {
		const SkeetoScriptMenuItem* item = SkeetoScriptMenuItemAt(g_menuSub, digit);
		if (!item) break;
		bool enabled = false;
		const wchar_t* hint = UiText(UiId::ScriptParryEntryHint, L"");
		if (item->action == SkeetoScriptMenuAction::ToggleJockeyLeap) {
			enabled = g_optJockeyLeap;
			hint = UiText(UiId::ScriptJockeyLeapHint, L"    Jockey 起跳时播放提示音。");
		} else if (item->action == SkeetoScriptMenuAction::ToggleScorch) {
			enabled = g_optScorch;
			hint = UiText(UiId::ScorchDecalsHint, L"    开启后被燃烧瓶灼烧后的地面会显示烧焦的痕迹。");
		} else if (item->action == SkeetoScriptMenuAction::ToggleGunReverb) {
			enabled = g_optGunReverb;
			hint = UiText(UiId::ScriptGunReverbHint, L"    按所在空间播放枪声混响。音效为 sound\\skeeto\\reverb\\room1.wav 到 room4.wav，支持松散文件和已挂载 VPK。与「关闭空间混响」互斥。");
		} else if (item->action == SkeetoScriptMenuAction::OpenParry) {
			hint = UiText(UiId::ScriptParryEntryHint, L"    弹反、打碎石头或指定击杀成功时短闪白屏（白光可关闭并调节时长）并播放提示音。音效放在 sound\\skeeto\\parry\\。自己开的本地服还会短暂停慢游戏速度。");
		} else if (item->action == SkeetoScriptMenuAction::OpenSupplyScan) {
			hint = UiText(UiId::SupplyScanEntryHint, L"    按下绑定按键后，半径内的可拾取物资立刻按种类穿墙描边，持续到设定的时间。扫描波只是向外扩开的提示，不决定哪些物资会亮。控制台绑定：bind <按键> skeeto_supply_scan。");
		} else if (item->action == SkeetoScriptMenuAction::OpenAlarmCarGlow) {
			hint = UiText(UiId::AlarmCarGlowEntryHint, L"    只提示仍可触发的警报车；不改触发距离。默认关。");
		} else if (item->action == SkeetoScriptMenuAction::OpenClientPerf) {
			hint = UiText(UiId::ClientPerfEntryHint, L"    按组写入 ConVar；关闭还原本组。不含加载提速已管的 mod_load_*。收益因机而异，默认关。");
		} else if (item->action == SkeetoScriptMenuAction::OpenFpb) {
			hint = UiText(UiId::FpbEntryHint, L"    第一人称显示本机身体；可藏头/手臂并调节位置。仅本机渲染，默认关。");
		}
		const bool opens = item->action == SkeetoScriptMenuAction::OpenParry
			|| item->action == SkeetoScriptMenuAction::OpenSupplyScan
			|| item->action == SkeetoScriptMenuAction::OpenAlarmCarGlow
			|| item->action == SkeetoScriptMenuAction::OpenClientPerf
			|| item->action == SkeetoScriptMenuAction::OpenFpb;
		if (opens)
			wcsncpy_s(buf, _countof(buf), UiText(item->labelId, item->label), _TRUNCATE);
		else
			swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, opens ? cText : col(enabled), buf);
		y += lh;
		y = SurfWrapDesign(y, cHint, hint, MenuHintGap());
	}
} else {
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_96e9439f, L"此页将一些依赖nut脚本（Vscript）的功能转化为服务器内可用的客户端功能（Skeetoscript），改善视听与操作体验。"), MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_2171be0a, L"因为无法照搬原有逻辑，skt从结果反推客户端实现，效果上可能无法完全还原。"), MenuHintGap());
y = SurfWrapDesign(y, cHint, UiText(UiId::Text_4517a787, L"此页选项在联机服务器内也会生效。"), MenuHintGap());
y += 4;
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 1), onoff(g_optClientLowHealthCue));
MenuRenumberItem(buf, _countof(buf), 1);
line(y, col(g_optClientLowHealthCue), buf);
y += lh;
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_88e5060f, L"    站立时血量首次降到 39% 闪一次；倒地后余量 ≤72 也会闪（仅倒地，回血后可再触发）"), MenuHintGap());
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 2), onoff(g_optClientHealFade));
MenuRenumberItem(buf, _countof(buf), 2);
line(y, col(g_optClientHealFade), buf);
y += lh;
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_1039ff3e, L"    吃止痛药 / 打肾上腺素时闪一次绿屏"), MenuHintGap());
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 3), onoff(g_optClientEmptyMagSound));
MenuRenumberItem(buf, _countof(buf), 3);
line(y, col(g_optClientEmptyMagSound), buf);
y += lh;
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_74c4147f, L"    弹匣打空或空仓扣扳机时播放 dryfire 音效（需 sound/emsc/* 素材）"), MenuHintGap());
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 4), onoff(g_optClientLowAmmoSound));
MenuRenumberItem(buf, _countof(buf), 4);
line(y, col(g_optClientLowAmmoSound), buf);
y += lh;
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_ee6756d8, L"    主武器弹匣余量低于 20% 时，每次射击播放机械点击声（需 sound/lasc/click 素材）"), MenuHintGap());
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 5), onoff(g_optClientShellImpact));
MenuRenumberItem(buf, _countof(buf), 5);
line(y, col(g_optClientShellImpact), buf);
y += lh;
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_46a57202, L"    射击后延迟播放弹壳落地声（需 sound/sis/* 素材；对应工坊 Shell Impact Sounds）"), MenuHintGap());
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 6), onoff(g_optClientClankReload));
MenuRenumberItem(buf, _countof(buf), 6);
line(y, col(g_optClientClankReload), buf);
y += lh;
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_cdf4601a, L"    换弹时按武器类型延迟播放弹匣落地声（需 weapons/spent_mags/* 素材；对应工坊 Clank!）"), MenuHintGap());
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 7),
	onoff(g_optClientHoldSemiFire));
MenuRenumberItem(buf, _countof(buf), 7);
line(y, cText, buf);
y += lh;
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 8),
	onoff(g_optShotgunReloadPump || g_optShotgunReloadAuto));
MenuRenumberItem(buf, _countof(buf), 8);
line(y, cText, buf);
y += lh;
if (g_optClientHoldSemiFire) {
	// Live stage for this row, read in game without a log.
	swprintf_s(buf, 192, UiText(UiId::TextHoldSemiStatus, L"    当前状态：%s"), HoldSemiStatusText());
	y = SurfWrapDesign(y, cHint, buf, MenuHintGap());
}
swprintf_s(buf, 192, SkeetoScriptMenuLabel(0, 9), onoff(g_optLocalViewRoll));
MenuRenumberItem(buf, _countof(buf), 9);
line(y, cText, buf);
y += lh;
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_9d21937e, L"    左右移动时视角轻微倾斜（sv_rollangle / sv_rollspeed；对应工坊 Black Mesa View Tilt）"), MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_04349a9b, L"    客户端视觉效果；本地服和联机服务器均可用，换图后会自动重设"), MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::DissolvePageNext, L"    下一页：感染者尸体粒子消散。"), MenuHintGap());
}
MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
if (!g_menuLayoutDry && subN > 1) {
	const wchar_t* tip = g_menuSub == 0
		? UiText(UiId::Text_b825dd88, L"→ 下一页（→键）")
		: (g_menuSub + 1 < subN
			? UiText(UiId::ScriptPageBoth, L"← 上一页 / → 下一页")
			: UiText(UiId::Text_465c2dbc, L"← 上一页（←键）"));
	static unsigned long s_sktScriptPageTipFont = 0;
	static int s_sktScriptPageTipFontEpoch = 0;
	const unsigned long useFont = MenuOutlineTipFont(&s_sktScriptPageTipFont, &s_sktScriptPageTipFontEpoch);
	const int tipY = MenuSy(g_menuFrameDesignH - MenuFooterReserve() - MenuDesignLineH());
	const int tipX = MenuSx(14);
	const int tipMaxR = MenuSx(MenuFrameDesignW() - 14);
	int drawX = tipX;
	const int tipW = SurfTextWFont(useFont, tip);
	if (drawX + tipW > tipMaxR) drawX = tipMaxR - tipW;
	if (drawX < tipX) drawX = tipX;
	SurfTextAt(useFont, drawX, tipY, RGB(255, 56, 56), tip);
}
footerNav();

}
