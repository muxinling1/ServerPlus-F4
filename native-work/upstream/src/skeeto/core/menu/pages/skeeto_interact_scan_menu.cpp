#include "menu/pages/skeeto_interact_scan_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "clientux/scan/skeeto_clientux_scan.h"
#include "clientux/system/skeeto_no_corpse.h"
#include "settings/skeeto_listen_local_settings.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "settings/skeeto_scan_outline_settings.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "shared/skeeto_acid_externs.h"
#include "clientux/scan/skeeto_acid_outline.h"
#include "clientux/system/skeeto_hold_to_fire_externs.h"

bool InteractScanMenuAdjust(int direction) {
	if (g_menuPage != kMenuPageInteractScan) return false;
	const InteractScanMenuItem* item = InteractScanMenuItemAt(g_interactScanSel + 1);
	if (!item || !InteractScanAdjustable(item->action)) return true;
	if (item->action == InteractScanMenuAction::AdjustRadius) {
		const int next = ClampAdd(g_interactScanRadius, direction * 200, 400, 3200);
		if (next == g_interactScanRadius) return true;
		g_interactScanRadius = next;
	} else {
		const int next = ClampAdd(g_interactScanHoldSec, direction, 1, 15);
		if (next == g_interactScanHoldSec) return true;
		g_interactScanHoldSec = next;
	}
	SaveSettings();
	return true;
}

bool InteractScanMenuKey(int digit) {
	if (g_menuPage != kMenuPageInteractScan) return false;

	if (digit == 0) {
		g_menuPage = kMenuPageCombatVisual;
		g_menuSub = 1;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const InteractScanMenuItem* item = InteractScanMenuItemAt(digit);
	if (!item) return true;
	if (InteractScanAdjustable(item->action)) {
		g_interactScanSel = digit - 1;
		EngClientCmd("play buttons/button14");
		return true;
	}
	switch (item->action) {
	case InteractScanMenuAction::Toggle:
		g_optInteractScan = !g_optInteractScan;
		if (!g_optInteractScan) g_interactScanRelease = true;
		break;
	case InteractScanMenuAction::CycleColor:
		g_interactScanColor = (AcidOutlineNormColor(g_interactScanColor) + 1) % kAcidOutlineColorCount;
		break;
	default:
		return true;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

bool ClientUxScanMenuAdjust(int direction) {
	if (g_menuPage == kMenuPageViewRollSetup) {
		MenuAdjustViewRoll(direction);
		return true;
	}
	if (g_menuPage == kMenuPageAcidOutlineSetup) {
		MenuCycleAcidOutlineRadius(direction);
		return true;
	}
	if (g_menuPage == kMenuPageAlarmCarGlow) {
		MenuCycleAlarmCarGlowRange(direction);
		SaveSettings();
		return true;
	}
	if (g_menuPage == kMenuPageDissolveSetup) {
		MenuAdjustDissolveMs(direction * kDissMsStep);
		return true;
	}
	return false;
}

bool ClientUxScanMenuKey(int digit) {
	if (g_menuPage == kMenuPageAlarmCarGlow) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript;
			g_menuSub = 2;
			g_menuPagePrev = kMenuPageSkeetoScript;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const AlarmCarGlowMenuItem* item = AlarmCarGlowMenuItemAt(digit);
		if (!item) return true;
		switch (item->action) {
		case AlarmCarGlowMenuAction::Toggle:
			g_optAlarmCarGlow = !g_optAlarmCarGlow;
			if (!g_optAlarmCarGlow) AlarmCarGlowClear(true);
			break;
		case AlarmCarGlowMenuAction::CycleRange:
			MenuCycleAlarmCarGlowRange(+1);
			break;
		case AlarmCarGlowMenuAction::CycleColor:
			MenuCycleAlarmCarGlowColor();
			break;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageViewRollSetup) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const ViewRollMenuItem* item = ViewRollMenuItemAt(digit);
		if (!item) return true;
		switch (item->action) {
		case ViewRollMenuAction::Toggle:
			g_optLocalViewRoll = !g_optLocalViewRoll;
			ClientUxApplyViewRoll(true);
			SaveSettings();
			Log("menu: clientViewRoll=%d angle=%d speed=%d",
				g_optLocalViewRoll ? 1 : 0, g_optLocalViewRollAngle, g_optLocalViewRollSpeed);
			break;
		case ViewRollMenuAction::SelectAngle:
			g_viewRollAdjSel = 0;
			break;
		case ViewRollMenuAction::SelectSpeed:
			g_viewRollAdjSel = 1;
			break;
		}
		MenuMarkDirty();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageCampaignOutline) {
		if (digit == 0) {
			g_menuPage = kMenuPageCombatVisual;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (digit < 1 || digit > CampaignOutlineMenuCount()) return true;
		switch (kCampaignOutlineMenuItems[digit - 1].action) {
		case CampaignOutlineMenuAction::Car: g_optCampaignTankPropOutline = !g_optCampaignTankPropOutline; break;
		case CampaignOutlineMenuAction::Witch: g_optCampaignWitchOutline = !g_optCampaignWitchOutline; break;
		case CampaignOutlineMenuAction::TankBody: g_optCampaignTankBodyOutline = !g_optCampaignTankBodyOutline; break;
		case CampaignOutlineMenuAction::TankBodyColor: g_campaignTankBodyColor = (g_campaignTankBodyColor + 1) % kAcidOutlineColorCount; break;
		case CampaignOutlineMenuAction::CarColor: g_campaignTankPropColor = (g_campaignTankPropColor + 1) % kAcidOutlineColorCount; break;
		case CampaignOutlineMenuAction::WitchColor: g_campaignWitchColor = (g_campaignWitchColor + 1) % kAcidOutlineColorCount; break;
		case CampaignOutlineMenuAction::Range:
			g_campaignOutlineRange = g_campaignOutlineRange == 600 ? 1000 : g_campaignOutlineRange == 1000 ? 1500 : g_campaignOutlineRange == 1500 ? 2000 : 600;
			break;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageAcidOutlineSetup) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript;
			g_menuSub = 1;
			g_menuPagePrev = kMenuPageSkeetoScript;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const AcidOutlineMenuItem* item = AcidOutlineMenuItemAt(digit);
		if (!item) return true;
		switch (item->action) {
		case AcidOutlineMenuAction::Toggle:
			AcidOutlineSetEnabled(!g_optClientAcidOutline);
			Log("menu: clientAcidOutline=%d", g_optClientAcidOutline ? 1 : 0);
			SaveSettings();
			EngClientCmd("play buttons/button14");
			return true;
		case AcidOutlineMenuAction::CycleRadius:
			MenuCycleAcidOutlineRadius(+1);
			return true;
		case AcidOutlineMenuAction::CycleWidth:
			MenuCycleAcidOutlineWidth();
			return true;
		case AcidOutlineMenuAction::CycleColor:
			MenuCycleAcidOutlineColor();
			return true;
		}
		return true;
	}
	if (g_menuPage == kMenuPageDissolveSetup) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript;
			g_menuSub = 1;
			g_menuPagePrev = kMenuPageSkeetoScript;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const DissolveMenuItem* item = DissolveMenuItemAt(digit);
		if (!item) return true;
		switch (item->action) {
		case DissolveMenuAction::ToggleSi:
			g_optClientCorpseDissolve = !g_optClientCorpseDissolve;
			if (g_optClientCorpseDissolve && g_optClientNoCorpseSi) {
				g_optClientNoCorpseSi = false;
				ClientUxApplyNoCorpseCvars(true);
				ClientUxDropNoCorpseKind(true);
				if (!g_optClientNoCorpseCi) ClientUxReleaseNoCorpseTracks();
			}
			Log("menu: clientCorpseDissolveSi=%d", g_optClientCorpseDissolve ? 1 : 0);
			break;
		case DissolveMenuAction::ToggleCi:
			g_optClientCorpseDissolveCi = !g_optClientCorpseDissolveCi;
			if (g_optClientCorpseDissolveCi && g_optClientNoCorpseCi) {
				g_optClientNoCorpseCi = false;
				ClientUxApplyNoCorpseCvars(true);
				ClientUxDropNoCorpseKind(false);
				if (!g_optClientNoCorpseSi) ClientUxReleaseNoCorpseTracks();
			}
			Log("menu: clientCorpseDissolveCi=%d", g_optClientCorpseDissolveCi ? 1 : 0);
			break;
		case DissolveMenuAction::CycleType:
			g_optClientDissolveType = (g_optClientDissolveType + 1) % 4;
			Log("menu: clientDissolveType=%d", g_optClientDissolveType);
			break;
		case DissolveMenuAction::AdjustMs:
			return true;
		case DissolveMenuAction::ToggleRagClean:
			g_optClientDissolveRagClean = !g_optClientDissolveRagClean;
			if (!g_optClientDissolveRagClean) g_dissRagCleanNextAt = 0;
			Log("menu: clientDissolveRagClean=%d", g_optClientDissolveRagClean ? 1 : 0);
			break;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageShotgunReload) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const ShotgunReloadMenuItem* item = ShotgunReloadMenuItemAt(digit);
		if (!item) return true;
		switch (item->action) {
		case ShotgunReloadMenuAction::TogglePump: g_optShotgunReloadPump = !g_optShotgunReloadPump; break;
		case ShotgunReloadMenuAction::ToggleAuto: g_optShotgunReloadAuto = !g_optShotgunReloadAuto; break;
		}
		SaveSettings();
		Log("menu: shotgunReload pump=%d auto=%d", g_optShotgunReloadPump ? 1 : 0, g_optShotgunReloadAuto ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return true;
	}
	return false;
}

