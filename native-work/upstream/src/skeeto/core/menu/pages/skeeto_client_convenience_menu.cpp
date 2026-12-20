#include "menu/pages/skeeto_client_convenience_menu.h"
#include "clientux/system/skeeto_cfg_override_externs.h"
#include "clientux/system/skeeto_bot_names.h"
#include "settings/skeeto_client_visual_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "clientux/system/skeeto_no_corpse.h"

bool ClientConvenienceMenuKey(int digit) {
	if (g_menuPage != kMenuPageClientConvenience) return false;

	if (digit == 0) {
		g_menuPage = 0;
		g_menuSub = 1;
		g_menuPagePrev = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const ClientConvenienceMenuItem* item = ClientConvenienceMenuItemAt(g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case ClientConvenienceMenuAction::OpenBotNames:
		g_menuPage = kMenuPageBotNames;
		g_botNameMenuStatus[0] = 0;
		EngClientCmd("play buttons/button14");
		return true;
	case ClientConvenienceMenuAction::ToggleIdleFlashlight:
		g_optClientIdleFlashlight = !g_optClientIdleFlashlight;
		IdleFlashlightResetState("menu");
		Log("menu: clientIdleFlashlight=%d", g_optClientIdleFlashlight ? 1 : 0);
		break;
	case ClientConvenienceMenuAction::ToggleIdleViewRestore:
		g_optClientIdleViewRestore = !g_optClientIdleViewRestore;
		if (!g_optClientIdleViewRestore)
			IdleViewRestoreReset("menu");
		Log("menu: clientIdleViewRestore=%d", g_optClientIdleViewRestore ? 1 : 0);
		break;
	case ClientConvenienceMenuAction::ToggleIdlePersonRestore:
		g_optClientIdlePersonRestore = !g_optClientIdlePersonRestore;
		IdlePersonRestoreReset();
		break;
	case ClientConvenienceMenuAction::ToggleIdleWeaponRestore:
		g_optClientIdleWepRestore = !g_optClientIdleWepRestore;
		if (!g_optClientIdleWepRestore) IdleWepRestoreReset("menu");
		Log("menu: clientIdleWepRestore=%d", g_optClientIdleWepRestore ? 1 : 0);
		break;
	case ClientConvenienceMenuAction::ToggleAutoClearDatacache:
		g_optClientAutoClearDatacache = !g_optClientAutoClearDatacache;
		if (!g_optClientAutoClearDatacache)
			MemoryHudCancelAutoClearPending();
		Log("menu: clientAutoClearDatacache=%d", g_optClientAutoClearDatacache ? 1 : 0);
		break;
	case ClientConvenienceMenuAction::ClearDatacacheNow:
		MemoryHudRequestManualClear();
		EngClientCmd("play buttons/button14");
		return true;
	case ClientConvenienceMenuAction::OpenCfgOverride:
		g_menuPage = kMenuPageCfgOverride;
		g_menuSub = 0;
		if (g_cfgOvNeedScan) CfgOvMenuScanPresets();
		if (g_cfgOverridePreset[0] && !g_cfgOvLoaded)
			CfgOvMenuLoadCurrent();
		EngClientCmd("play buttons/button14");
		return true;
	case ClientConvenienceMenuAction::OpenSilentSi:
		g_menuPage = kMenuPageSilentSi;
		EngClientCmd("play buttons/button14");
		return true;
	case ClientConvenienceMenuAction::OpenWModelScale:
		g_menuPage = kMenuPageWModelScale;
		g_menuSub = 0;
		EngClientCmd("play buttons/button14");
		return true;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

bool ForceCvarMenuAdjust(int direction) {
	if (g_menuPage != kMenuPageForceCvar) return false;
	if (g_menuSub == 0)
		MenuAdjustFlashlightBrightnessForMenu(direction);
	return true;
}

bool ForceCvarMenuKey(int digit) {
	if (g_menuPage != kMenuPageForceCvar) return false;

	if (digit == 0) {
		g_menuPage = 9;
		g_menuSub = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const ForceCvarMenuItem* item = ForceCvarMenuItemAt(g_menuSub, digit);
	if (!item) return true;
	switch (item->action) {
	case ForceCvarMenuAction::ToggleNoGroundCorpses:
		g_optClientNoGroundCorpses = !g_optClientNoGroundCorpses;
		ClientUxApplyNoCorpseCvars(true);
		break;
	case ForceCvarMenuAction::ToggleDirectorHud:
		g_optClientDirectorHud = !g_optClientDirectorHud;
		ClientUxApplyDirectorHud(true);
		break;
	case ForceCvarMenuAction::ToggleFog:
		g_optClientForceFog = !g_optClientForceFog;
		ClientUxApplyForceCvars(true);
		break;
	case ForceCvarMenuAction::ToggleFarZ:
		g_optClientForceFarZ = !g_optClientForceFarZ;
		ClientUxApplyForceCvars(true);
		break;
	case ForceCvarMenuAction::ToggleFlashlight:
		g_optClientForceFlashlight = !g_optClientForceFlashlight;
		ClientUxApplyForceCvars(true);
		break;
	case ForceCvarMenuAction::ResetFlashlightBrightness:
		g_clientFlashlightBrightnessQ = 1;
		ClientUxApplyForceCvars(true);
		break;
	case ForceCvarMenuAction::ToggleNoModelDecals:
		g_optClientNoModelDecals = !g_optClientNoModelDecals;
		ClientUxApplyForceCvars(true);
		break;
	case ForceCvarMenuAction::OpenColorCorrection:
		g_menuPage = kMenuPageColorCorrection;
		g_menuSub = 0;
		EngClientCmd("play buttons/button14");
		return true;
	case ForceCvarMenuAction::ToggleWeather:
		g_optClientDisableWeather = !g_optClientDisableWeather;
		ClientUxApplyForceCvars(true);
		break;
	case ForceCvarMenuAction::ToggleFullbright:
		g_optClientFullbright = !g_optClientFullbright;
		ClientUxApplyForceCvars(true);
		break;
	default:
		return true;
	}
	SaveSettings();
	Log("menu: forceCvar director=%d fog=%d farz=%d meleeSwing=%d flashlight=%d noModelDecals=%d weather=%d fullbright=%d",
		g_optClientDirectorHud ? 1 : 0, g_optClientForceFog ? 1 : 0,
		g_optClientForceFarZ ? 1 : 0, g_optClientForceMeleeSwing ? 1 : 0,
		g_optClientForceFlashlight ? 1 : 0, g_optClientNoModelDecals ? 1 : 0,
		g_optClientDisableWeather ? 1 : 0, g_optClientFullbright ? 1 : 0);
	EngClientCmd("play buttons/button14");
	return true;
}

bool WModelScaleMenuAdjust(int direction) {
	if (g_menuPage != kMenuPageWModelScale) return false;
	float* value = WModelScaleSelectedValue();
	if (!value) return true;
	const float next = WModelScaleClamp(*value + (float)direction * 0.10f);
	if (next == *value) return true;
	*value = next;
	SaveSettings();
	return true;
}

bool WModelScaleMenuKey(int digit) {
	if (g_menuPage != kMenuPageWModelScale) return false;

	if (digit == 0) {
		g_menuPage = kMenuPageClientConvenience;
		g_menuSub = 1;
		g_menuPagePrev = kMenuPageClientConvenience;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const WModelScaleMenuItem* item = WModelScaleMenuItemAt(g_menuSub, digit);
	if (!item) return true;
	switch (item->action) {
	case WModelScaleMenuAction::ToggleEnabled:
		g_optWModelScale = !g_optWModelScale;
		g_wmsMenuSel = 0;
		Log("menu: wmodel_scale=%d", g_optWModelScale ? 1 : 0);
		break;
	case WModelScaleMenuAction::Si:
		g_wmsMenuSel = 1;
		break;
	case WModelScaleMenuAction::Common:
		g_wmsMenuSel = 2;
		break;
	default:
		return true;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}