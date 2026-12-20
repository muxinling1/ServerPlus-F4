#include "menu/pages/skeeto_hit_feedback_menu.h"
#include "menu/pages/skeeto_feedback_picker.h"
#include "clientux/combat/skeeto_hit_feedback.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "hud/satellite/skeeto_hud.h"
#include "clientux/combat/skeeto_style.h"
#include "shared/skeeto_runtime.h"

int HitFeedbackMenuPageCount() {
	return kHitFeedbackMenuPageCount;
}

bool HitFeedbackMenuKey(int digit) {
	if (g_menuPage != kMenuPageHitFeedback) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageRoot;
		g_menuSub = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const HitFeedbackMenuItem* item = HitFeedbackMenuItemAt(g_menuSub, digit);
	if (!item) return false;
	if (item->targetPage >= 0) {
		g_menuPage = item->targetPage;
		g_menuSub = 0;
		if (item->action == HitFeedbackMenuAction::OpenFeedbackPicker) FeedbackPickerCollect();
		MenuMarkDirty();
		return true;
	}
	switch (item->action) {
	case HitFeedbackMenuAction::ToggleSpecialKill:
		g_optKillFx = !g_optKillFx;
		WorldNoticeClearUnusedTrackers();
		Log("menu: killFx=%d", g_optKillFx ? 1 : 0);
		if (g_optKillFx) HitFeedbackMenuOnKillFxEnabled();
		break;
	case HitFeedbackMenuAction::ToggleFriendlyFire:
		g_optFf = !g_optFf;
		if (g_optFf && g_optIcon) HitFeedbackMenuPrecache("menu-friendly-fire");
		Log("menu: ff=%d", g_optFf ? 1 : 0);
		break;
	case HitFeedbackMenuAction::AdjustVolume:
	case HitFeedbackMenuAction::CycleJsonLimit:
	case HitFeedbackMenuAction::CycleParticleManifestLimit:
	case HitFeedbackMenuAction::CycleHitMode:
	case HitFeedbackMenuAction::CycleStreakWindow:
	case HitFeedbackMenuAction::CycleCommonStyle:
	case HitFeedbackMenuAction::CycleSpecialStyle:
		return MenuSelectChoice(digit);
	case HitFeedbackMenuAction::CycleBossHitTrigger:
		g_optBossHitActiveOnly = !g_optBossHitActiveOnly;
		break;
	case HitFeedbackMenuAction::ToggleBloodSplat:
		g_optBloodSplat = !g_optBloodSplat;
		if (!g_optBloodSplat) HitFeedbackMenuOnBloodSplatDisabled();
		break;
	case HitFeedbackMenuAction::ToggleHeadHit:
		HitFeedbackSetHeadHitEnabled(!g_optHitHead);
		if (g_optHitHead && g_optIcon) HitFeedbackMenuPrecache("menu-head-hit");
		break;
	case HitFeedbackMenuAction::ToggleWorkshopRecovery:
		g_optFeedbackWorkshopRecovery = !g_optFeedbackWorkshopRecovery;
		break;
	case HitFeedbackMenuAction::ToggleThrowVoice:
		g_optCfThrowVoice = !g_optCfThrowVoice; // pump 下一帧重算 ready/hook 状态
		break;
	case HitFeedbackMenuAction::ToggleParticlePlatform:
		g_optSkeetoParticlePlatform = !g_optSkeetoParticlePlatform;
		Log("menu: skeetoParticlePlatform saved=%d effective=%d cmdOverride=%d (restart required)",
			g_optSkeetoParticlePlatform ? 1 : 0,
			HitFeedbackMenuParticlePlatformEffective() ? 1 : 0,
			HitFeedbackMenuParticlePlatformCmdOverride());
		break;
	case HitFeedbackMenuAction::ToggleSound:
		g_optSound = !g_optSound;
		Log("menu: sound=%d", g_optSound ? 1 : 0);
		break;
	case HitFeedbackMenuAction::ToggleInterruptSound:
		g_optFeedbackInterruptSound = !g_optFeedbackInterruptSound;
		break;
	case HitFeedbackMenuAction::ToggleIcon:
		g_optIcon = !g_optIcon;
		if (g_optIcon) HitFeedbackMenuPrecache("menu-icon");
		else HitFeedbackMenuOnIconDisabled();
		Log("menu: icon=%d", g_optIcon ? 1 : 0);
		break;
	case HitFeedbackMenuAction::ToggleSpecialVisual:
		g_optSiVisual = !g_optSiVisual;
		if (g_optSiVisual && g_optIcon) HitFeedbackMenuPrecache("menu-si-visual");
		Log("menu: siVisual=%d", g_optSiVisual ? 1 : 0);
		break;
	case HitFeedbackMenuAction::ToggleSpecialSound:
		g_optSiSound = !g_optSiSound;
		Log("menu: siSound=%d", g_optSiSound ? 1 : 0);
		break;
	default:
		return false;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

bool HitFeedbackMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageHitFeedback) return false;
	const auto* item = HitFeedbackMenuItemAt(g_menuSub, MenuChoiceDigit());
	if (!item) return true;
	switch (item->action) {
	case HitFeedbackMenuAction::AdjustVolume:
		g_optSfxVol = ClampAdd(g_optSfxVol, dir * 10, 0, 100);
		AudioMixerPushConVars();
		Log("menu: sfxVol=%d", g_optSfxVol);
		break;
	case HitFeedbackMenuAction::CycleJsonLimit:
		DlcSetStyleLimit(MenuCycleValue(kDlcStyleLimits, DlcStyleLimit(), dir));
		break;
	case HitFeedbackMenuAction::CycleParticleManifestLimit:
		g_skeetoParticleManifestLimit = MenuCycleValue(kSkeetoParticleManifestLimits, g_skeetoParticleManifestLimit, dir);
		break;
	case HitFeedbackMenuAction::CycleHitMode:
		g_optHitMode = (g_optHitMode + dir + 3) % 3;
		Log("menu: hitMode=%d", g_optHitMode);
		break;
	case HitFeedbackMenuAction::CycleStreakWindow:
		HitFeedbackMenuCycleStreakWindow(dir);
		Log("menu: feedbackStreakWindow=%d", g_feedbackStreakWindowSec);
		break;
	case HitFeedbackMenuAction::CycleCommonStyle:
	case HitFeedbackMenuAction::CycleSpecialStyle: {
		const char* channel = item->action == HitFeedbackMenuAction::CycleCommonStyle ? "ci" : "si";
		const char* id = DlcCycleChannel(channel, dir);
		HitFeedbackMenuResetStyleStreaks();
		Log("menu: %sStyle=%s", channel, id);
		if (g_engine && EngInGame() && !EngDrawingLoading())
			HitFeedbackMenuPrecache("menu-selection");
		break;
	}
	default:
		return true;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}
