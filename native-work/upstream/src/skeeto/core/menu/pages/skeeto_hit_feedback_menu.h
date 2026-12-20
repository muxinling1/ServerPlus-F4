#pragma once
#include "clientux/combat/skeeto_hit_feedback_externs.h"
#include "clientux/combat/skeeto_throw_notice.h"
#include "settings/skeeto_hit_feedback_settings.h"
#include "settings/skeeto_clientux_settings.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include "bus/skeeto_host.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include <Windows.h>

enum class HitFeedbackMenuAction : unsigned char {
	ToggleParticlePlatform,
	ToggleSound,
	ToggleInterruptSound,
	ToggleIcon,
	CycleHitMode,
	CycleStreakWindow,
	CycleCommonStyle,
	CycleSpecialStyle,
	ToggleSpecialVisual,
	ToggleSpecialSound,
	ToggleSpecialKill,
	ToggleFriendlyFire,
	AdjustVolume,
	CycleJsonLimit,
	CycleParticleManifestLimit,
	CycleBossHitTrigger,
	ToggleBloodSplat,
	ToggleWorkshopRecovery,
	ToggleHeadHit,
	ToggleThrowVoice,
	OpenFeedbackPicker,
	OpenCfFeedback,
	OpenDamageNumbers,
};
struct HitFeedbackMenuItem {
	UiId labelId;
	const wchar_t* label;
	UiId alternateLabelId;
	const wchar_t* alternateLabel;
	HitFeedbackMenuAction action;
	bool hasAlternateLabel;
	int targetPage;
};
inline constexpr HitFeedbackMenuItem kHitFeedbackMenuItems[] = {
	{UiId::Text_883bd372, L"[1] 总音效开关 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleSound, false, -1},
	{UiId::Text_17738d49, L"[2] 总画面开关 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleIcon, false, -1},
	{UiId::Text_2e13bda0, L"[3] 反馈音量 【%d%%】", UiId{}, L"", HitFeedbackMenuAction::AdjustVolume, false, -1},
	{UiId::FeedbackSoundPlayback, L"[4] 音效播放方式 【%s】", UiId{}, L"", HitFeedbackMenuAction::ToggleInterruptSound, false, -1},
	{UiId::Text_5e274d23, L"[5] 连杀规则 【%d秒窗口，最高档保持】", UiId::Text_2354993e, L"[5] 连杀规则 【默认循环】", HitFeedbackMenuAction::CycleStreakWindow, true, -1},
	{UiId::Text_b392dd20, L"[6] 普感素材包 【%s】", UiId{}, L"", HitFeedbackMenuAction::CycleCommonStyle, false, -1},
	{UiId::Text_1f0cd1ec, L"[7] 特感素材包 【%s】", UiId{}, L"", HitFeedbackMenuAction::CycleSpecialStyle, false, -1},
	{UiId::Text_dcafede6, L"[8] 特感画面 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleSpecialVisual, false, -1},
	{UiId::Text_d55e1d44, L"[9] 特感音效 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleSpecialSound, false, -1},

	{UiId::FeedbackPickerEnter, L"[1] 自由组合（图标 / 配音）【进入设置】", UiId{}, L"", HitFeedbackMenuAction::OpenFeedbackPicker, false, kMenuPageFeedbackPicker},
	{UiId::CfHudEntry, L"[2] CF 生化 / 挑战反馈 【进入设置】", UiId{}, L"", HitFeedbackMenuAction::OpenCfFeedback, false, kMenuPageCfFeedback},
	{UiId::ScriptDamageNumbersEntry, L"[3] 3D 伤害数字与击杀计数 【进入设置】", UiId{}, L"", HitFeedbackMenuAction::OpenDamageNumbers, false, kMenuPageDamageKillHud},
	{UiId::Text_f471ee0e, L"[4] 特殊击杀反馈 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleSpecialKill, false, -1},
	{UiId::Text_bb642853, L"[5] 友伤反馈 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleFriendlyFire, false, -1},
	{UiId::FeedbackThrowVoice, L"[6] 投掷喊话替换 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleThrowVoice, false, -1},
	{UiId::Text_40ba58f1, L"[7] 击中反馈(hit)单独开关 %s", UiId{}, L"", HitFeedbackMenuAction::CycleHitMode, false, -1},
	{UiId::BloodSplat, L"[8] 命中触发血肉音效 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleBloodSplat, false, -1},
	{UiId::FeedbackHeadHit, L"[9] 命中头部反馈 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleHeadHit, false, -1},
	{UiId::BossHitTrigger, L"[1] Tank/Witch Hit 触发 【%s】", UiId{}, L"", HitFeedbackMenuAction::CycleBossHitTrigger, false, -1},

	{UiId::Text_952b51df, L"[2] Skeeto粒子平台 %s", UiId::Text_f1a46dad, L"[2] Skeeto粒子平台 本次%s  默认%s", HitFeedbackMenuAction::ToggleParticlePlatform, true, -1},
	{UiId::FeedbackJsonLimit, L"[3] JSON 数量上限 【%d 套】", UiId{}, L"", HitFeedbackMenuAction::CycleJsonLimit, false, -1},
	{UiId::ParticleManifestLimit, L"[4] 粒子清单上限 【%d 个】", UiId{}, L"", HitFeedbackMenuAction::CycleParticleManifestLimit, false, -1},
	{UiId::FeedbackWorkshopRecovery, L"[5] 工坊素材延迟加载补救 %s", UiId{}, L"", HitFeedbackMenuAction::ToggleWorkshopRecovery, false, -1},
};
inline constexpr int kHitFeedbackMenuItemCount = _countof(kHitFeedbackMenuItems);
inline constexpr int kHitFeedbackMenuPageCount = MenuPageCountForItems(kHitFeedbackMenuItemCount);

inline const HitFeedbackMenuItem* HitFeedbackMenuItemAt(int subpage, int digit) {
	if (digit < 1 || digit > kMenuItemsPerPage || subpage < 0 || subpage >= kHitFeedbackMenuPageCount)
		return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index < kHitFeedbackMenuItemCount ? &kHitFeedbackMenuItems[index] : nullptr;
}

bool HitFeedbackMenuKey(int digit);
bool HitFeedbackMenuAdjust(int dir);

// Paint body is large; see skeeto_hit_feedback_menu_paint.inl included below.
#include "menu/pages/skeeto_hit_feedback_menu_paint.inl"
