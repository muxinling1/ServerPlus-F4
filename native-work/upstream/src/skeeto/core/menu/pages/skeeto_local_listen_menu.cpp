#include "menu/pages/skeeto_local_listen_menu.h"
#include "clientux/listen/skeeto_listen_local.h"
#include "clientux/listen/skeeto_listen_slots_policy.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_clientux_settings.h"
#include "menu/pages/skeeto_tab_board_menu_externs.h"
#include "clientux/system/skeeto_no_corpse.h"
#include "settings/skeeto_client_visual_settings.h"

static void LocalListenMenuAdjustFootsteps(int delta) {
	if (!ListenDetectHost()) return;
	int level = g_optLocalDebugFootsteps;
	if (level < 1 || level > 3) level = 1;
	else level = 1 + ((level - 1 + (delta < 0 ? 2 : 1)) % 3);
	g_optLocalDebugFootsteps = level;
	ClientUxApplyForceCvars(true);
	SaveSettings();
	EngClientCmd("play buttons/button14");
}

bool LocalListenHubMenuAdjust(int direction) {
	if (g_menuPage == kMenuPageLocalDirector) {
		if (MenuShiftHeldBridge()) {
			g_localDirectorFont = ClampAdd(g_localDirectorFont, direction * kHudFontStep, kHudFontMin, kHudFontMax);
			ClampLocalDirectorHud();
			SaveSettings();
		} else {
			MenuBumpHudScaleBridge(&g_localDirectorScale, direction * kHudScaleStep);
		}
		return true;
	}
	if (g_menuPage == kMenuPageLocalDebugCvars && g_menuSub == 0) {
		LocalListenMenuAdjustFootsteps(direction);
		return true;
	}
	return false;
}

bool LocalListenHubMenuKey(int digit) {
	if (g_menuPage == kMenuPageLocalDebugCvars) {
		if (digit == 0) {
			g_menuPage = 8;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (!ListenDetectHost()) {
			EngClientCmd("play buttons/button10");
			return true;
		}
		const LocalDebugMenuItem* item = LocalDebugMenuItemAt(g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case LocalDebugMenuAction::ToggleNoise: g_optLocalDebugNoise = !g_optLocalDebugNoise; break;
		case LocalDebugMenuAction::ToggleSpawnAreas: g_optLocalDebugSpawnAreas = !g_optLocalDebugSpawnAreas; break;
		case LocalDebugMenuAction::ToggleHitboxes: g_optLocalDebugHitboxes = !g_optLocalDebugHitboxes; break;
		case LocalDebugMenuAction::ToggleFootsteps: g_optLocalDebugFootsteps = g_optLocalDebugFootsteps ? 0 : 1; break;
		case LocalDebugMenuAction::ToggleInferno: g_optLocalDebugInferno = !g_optLocalDebugInferno; break;
		case LocalDebugMenuAction::ToggleChainsaw: g_optLocalDebugChainsaw = !g_optLocalDebugChainsaw; break;
		case LocalDebugMenuAction::ToggleMeleeSwing: g_optClientForceMeleeSwing = !g_optClientForceMeleeSwing; break;
		case LocalDebugMenuAction::ToggleShowSwings: g_optLocalDebugShowSwings = !g_optLocalDebugShowSwings; break;
		case LocalDebugMenuAction::ToggleExplosiveRadius: g_optLocalDebugExplosiveRadius = !g_optLocalDebugExplosiveRadius; break;
		case LocalDebugMenuAction::ToggleTongue: g_optLocalDebugTongue = !g_optLocalDebugTongue; break;
		case LocalDebugMenuAction::ToggleTankRock: g_optLocalDebugTankRock = !g_optLocalDebugTankRock; break;
		case LocalDebugMenuAction::ToggleVomit: g_optLocalDebugVomit = !g_optLocalDebugVomit; break;
		}
		ClientUxApplyForceCvars(true);
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageLocalListen) {
		if (digit == 0) {
			g_menuPage = 0;
			g_menuSub = 1;
			g_menuPagePrev = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (!ListenDetectHost()) {
			Log("menu: local options locked (not listen host)");
			EngClientCmd("play buttons/button10");
			return true;
		}
		const LocalListenMenuItem* item = LocalListenMenuItemAt(g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case LocalListenMenuAction::CycleTick:
			g_optLocalTick = ListenCycleTick(g_optLocalTick);
			Log("menu: localTick=%d (map change)", g_optLocalTick);
			break;
		case LocalListenMenuAction::CycleNextbotRate:
			g_optLocalNb = CycleWrapBridge(g_optLocalNb, 0, 3);
			Log("menu: localNb=%d", g_optLocalNb);
			break;
		case LocalListenMenuAction::ToggleAllowZeroLerp:
			g_optLocalAllow0Lerp = !g_optLocalAllow0Lerp;
			Log("menu: localAllow0Lerp=%d", g_optLocalAllow0Lerp ? 1 : 0);
			break;
		case LocalListenMenuAction::CycleLerp:
			g_optLocalLerp = ListenCycleLerp(g_optLocalLerp);
			Log("menu: localLerp=%d", g_optLocalLerp);
			break;
		case LocalListenMenuAction::ToggleSoloIdle:
			g_optLocalIdleSolo = !g_optLocalIdleSolo;
			Log("menu: localIdleSolo=%d", g_optLocalIdleSolo ? 1 : 0);
			break;
		case LocalListenMenuAction::ToggleNoIdleDelay:
			g_optLocalIdleNoDelay = !g_optLocalIdleNoDelay;
			Log("menu: localIdleNoDelay=%d", g_optLocalIdleNoDelay ? 1 : 0);
			break;
		case LocalListenMenuAction::CycleAirAcceleration:
			g_optLocalAa = ListenCycleAa(g_optLocalAa);
			Log("menu: localAa=%d", g_optLocalAa);
			break;
		case LocalListenMenuAction::OpenCharacterSettings:
			g_menuPage = kMenuPageLocalCharacterHub;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		case LocalListenMenuAction::OpenDebugCvars:
			g_menuPage = kMenuPageLocalDebugCvars;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		case LocalListenMenuAction::OpenBugTool:
			g_menuPage = kMenuPageLocalBug;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		case LocalListenMenuAction::OpenListenDirector:
			g_menuPage = kMenuPageLocalDirector;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		case LocalListenMenuAction::ToggleNoFall:
			g_optLocalNoFall = !g_optLocalNoFall;
			ListenLocalOnNoFallMenuToggle();
			Log("menu: localNoFall=%d", g_optLocalNoFall ? 1 : 0);
			break;
		case LocalListenMenuAction::ToggleMeleeScriptTiming:
			g_optLocalMeleeScriptTiming = !g_optLocalMeleeScriptTiming;
			ListenLocalOnMeleeScriptMenuToggle(g_optLocalMeleeScriptTiming);
			Log("menu: localMeleeScriptTiming=%d", g_optLocalMeleeScriptTiming ? 1 : 0);
			break;
		case LocalListenMenuAction::TogglePausable:
			g_optLocalPausable = !g_optLocalPausable;
			Log("menu: localPausable=%d", g_optLocalPausable ? 1 : 0);
			break;
		case LocalListenMenuAction::ToggleBlockSmoker:
			g_optLocalBlockSmoker = !g_optLocalBlockSmoker;
			break;
		case LocalListenMenuAction::OpenSlots:
			g_menuPage = item->targetPage;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		}
		ClampListenOpts();
		SaveSettings();
		ListenMarkDirty();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageLocalSlots) {
		if (digit == 0) {
			g_menuPage = kMenuPageLocalListen;
			g_menuSub = 1;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const auto* item = SinglePageMenuItemAt(kLocalSlotsMenuItems, g_menuSub, digit);
		if (!item) return true;
		if (!ListenDetectHost()) {
			EngClientCmd("play buttons/button10");
			return true;
		}
		if (item->action == LocalSlotsMenuAction::Toggle)
			g_optLocalExpandedSlots = !g_optLocalExpandedSlots;
		else
			g_optLocalSlotCapacity = g_optLocalSlotCapacity == listen_slots::kDefaultExpandedCapacity
				? listen_slots::kExperimentalExpandedCapacity : listen_slots::kDefaultExpandedCapacity;
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageLocalBug) {
		if (digit == 0) {
			g_menuPage = kMenuPageLocalListen;
			g_menuSub = 1;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (!ListenDetectHost()) {
			EngClientCmd("play buttons/button10");
			return true;
		}
		const LocalBugMenuItem* item = SinglePageMenuItemAt(kLocalBugMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case LocalBugMenuAction::Toggle:
			g_optLocalBug = !g_optLocalBug;
			break;
		case LocalBugMenuAction::ToggleBoxes:
			g_optLocalBugBox = !g_optLocalBugBox;
			break;
		case LocalBugMenuAction::Teleport:
			if (!LocalListenMenuTeleportBug()) {
				EngClientCmd("play buttons/button10");
				return true;
			}
			EngClientCmd("play buttons/button14");
			return true;
		default:
			return true;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageLocalDirector) {
		if (digit == 0) {
			g_menuPage = kMenuPageLocalListen;
			g_menuSub = 1;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const LocalDirectorMenuItem* item = SinglePageMenuItemAt(kLocalDirectorMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case LocalDirectorMenuAction::Toggle:
			if (!ListenDetectHost()) {
				EngClientCmd("play buttons/button10");
				return true;
			}
			g_optLocalDirector = !g_optLocalDirector;
			break;
		case LocalDirectorMenuAction::AdjustScale:
			g_localDirectorScale = CycleStepBridge(g_localDirectorScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case LocalDirectorMenuAction::ResetPosition:
			LocalDirectorResetPos();
			break;
		default:
			return true;
		}
		ClampLocalDirectorHud();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageLocalCharacterHub) {
		if (digit == 0) {
			g_menuPage = 8;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (!ListenDetectHost()) {
			EngClientCmd("play buttons/button10");
			return true;
		}
		const LocalCharacterHubMenuItem* item = SinglePageMenuItemAt(kLocalCharacterHubMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case LocalCharacterHubMenuAction::ToggleCharChange: {
			const bool enabled = !g_optLocalCharChange;
			LocalListenMenuSetCharChange(enabled);
			SaveSettings();
			MenuMarkDirty();
			EngClientCmd("play buttons/button14");
			return true;
		}
		case LocalCharacterHubMenuAction::OpenPick:
			if (g_optLocalCharChange) {
				g_menuPage = kMenuPageLocalCharacterPick;
				EngClientCmd("play buttons/button14");
			} else {
				EngClientCmd("play buttons/button10");
			}
			return true;
		default:
			return true;
		}
	}
	if (g_menuPage == kMenuPageLocalCharacterPick) {
		if (digit == 0) {
			g_menuPage = kMenuPageLocalCharacterHub;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (!ListenDetectHost() || !g_optLocalCharChange) {
			EngClientCmd("play buttons/button10");
			return true;
		}
		if (digit >= 1 && digit <= 8) {
			LocalListenMenuPickCharacter(digit);
			EngClientCmd("play buttons/button14");
		}
		return true;
	}
	return false;
}