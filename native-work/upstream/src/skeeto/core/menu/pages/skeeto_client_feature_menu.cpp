#include "menu/pages/skeeto_client_feature_menu.h"
#include "settings/skeeto_client_visual_settings.h"
#include "settings/skeeto_clientux_settings.h"
#include "clientux/system/skeeto_bot_names.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "clientux/system/skeeto_script_extras.h"
#include "clientux/system/skeeto_screenfade.h"
#include "clientux/system/skeeto_throw_land.h"
#include "menu/pages/skeeto_client_feature_menu_externs.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "menu/pages/skeeto_world_notice_menu.h"
#include "clientux/listen/skeeto_listen_local.h"
#include "clientux/combat/skeeto_stagger_hud.h"
#include "clientux/system/skeeto_tank_predict.h"
#include "hud/satellite/skeeto_hud.h"
#include "settings/skeeto_client_visual_settings.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "clientux/combat/skeeto_stagger_hud.h"
#include "menu/pages/skeeto_local_listen_menu.h"
#include "clientux/system/skeeto_tank_predict_externs.h"

bool ClientFeatureHubMenuKey(int digit) {
	if (g_menuPage != kMenuPageSilentSi && g_menuPage != kMenuPageBotNames && g_menuPage != kMenuPageBotNameEdit
		&& g_menuPage != kMenuPageParryFlash && g_menuPage != kMenuPageThrowLand)
		return false;

	if (g_menuPage == kMenuPageSilentSi) {
		if (digit == 0) {
			g_menuPage = kMenuPageClientConvenience;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const SilentSiMenuItem* item = SinglePageMenuItemAt(kSilentSiMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case SilentSiMenuAction::Toggle:
			g_optClientSilentSi = !g_optClientSilentSi;
			SilentSiClear(g_optClientSilentSi && EngInGame());
			SilentSiMenuInvalidatePrepared();
			if (g_optClientSilentSi && SilentSiPrepareSounds() && EngInGame())
				SilentSiMenuScheduleTestIfInGame();
			Log("menu: clientSilentSi=%d", g_optClientSilentSi ? 1 : 0);
			break;
		case SilentSiMenuAction::ToggleProximity:
			g_optClientSilentSiProximity = !g_optClientSilentSiProximity;
			SilentSiMenuArmProximitySlots();
			Log("menu: clientSilentSiProximity=%d", g_optClientSilentSiProximity ? 1 : 0);
			break;
		case SilentSiMenuAction::CycleSource:
			g_optClientSilentSiSource = (g_optClientSilentSiSource + 1) % 2;
			SilentSiMenuInvalidatePrepared();
			SilentSiPrepareSounds();
			if (g_optClientSilentSi && EngInGame())
				SilentSiMenuScheduleTestIfInGame();
			Log("menu: clientSilentSiSource=%d", g_optClientSilentSiSource);
			break;
		default:
			return true;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}

	if (g_menuPage == kMenuPageBotNames) {
		if (digit == 0) {
			g_menuPage = kMenuPageClientConvenience;
			g_menuSub = 0;
			g_menuPagePrev = kMenuPageClientConvenience;
			g_botNameMenuStatus[0] = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const BotNamesMenuItem* item = SinglePageMenuItemAt(kBotNamesMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case BotNamesMenuAction::Toggle:
			g_optClientBotNames = !g_optClientBotNames;
			SaveSettings();
			Log("menu: clientBotNames=%d", g_optClientBotNames ? 1 : 0);
			EngClientCmd("play buttons/button14");
			return true;
		case BotNamesMenuAction::OpenEditRole0:
		case BotNamesMenuAction::OpenEditRole1:
		case BotNamesMenuAction::OpenEditRole2:
		case BotNamesMenuAction::OpenEditRole3:
		case BotNamesMenuAction::OpenEditRole4:
		case BotNamesMenuAction::OpenEditRole5:
		case BotNamesMenuAction::OpenEditRole6:
		case BotNamesMenuAction::OpenEditRole7:
			g_botNameMenuRole = (int)item->action - (int)BotNamesMenuAction::OpenEditRole0;
			g_botNameMenuStatus[0] = 0;
			g_menuPage = kMenuPageBotNameEdit;
			EngClientCmd("play buttons/button14");
			return true;
		default:
			return true;
		}
	}

	if (g_menuPage == kMenuPageBotNameEdit) {
		if (digit == 0) {
			g_menuPage = kMenuPageBotNames;
			g_botNameMenuStatus[0] = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (digit == 1) {
			EngClientCmd(BotNameApplyClipboard(g_botNameMenuRole)
				? "play buttons/button14" : "play buttons/button10");
			return true;
		}
		if (digit == 2) {
			if (g_botNameMenuRole < 0 || g_botNameMenuRole >= kBotNameCount) return true;
			BotNameResetValue(g_botNameMenuRole);
			SaveSettings();
			wcscpy_s(g_botNameMenuStatus, 128, UiText(UiId::Text_8b985de7, L"已恢复：该角色现在跟随原版或其它 Mod 的名字。"));
			Log("bot names: reset role=%s", kBotNameDefs[g_botNameMenuRole].setting);
			EngClientCmd("play buttons/button14");
			return true;
		}
		return true;
	}

	if (g_menuPage == kMenuPageParryFlash) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript;
			g_menuSub = 2;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const ParryFlashMenuItem* item = ParryFlashMenuItemAt(g_menuSub, digit);
		if (!item) return true;
		if (item->action == ParryFlashMenuAction::CycleSound) {
			ParrySoundCycle();
			SaveSettings();
			EngClientCmd("play buttons/button14");
			return true;
		}
		if (item->action == ParryFlashMenuAction::CycleFlashDuration) {
			g_parryFlashDurationTenths = g_parryFlashDurationTenths == 6 ? 1 : g_parryFlashDurationTenths + 1;
			SaveSettings();
			EngClientCmd("play buttons/button14");
			return true;
		}
		bool* value = ParryFlashMenuValue(item->action);
		if (!value) return true;
		*value = !*value;
		if (item->action == ParryFlashMenuAction::ToggleMaster && !g_optParry) {
			ScriptExtrasClearParry();
			ClientUxClearScreenFadeKind(3);
		}
		if (item->action == ParryFlashMenuAction::ToggleWhiteFlash && !g_optParryWhiteFlash)
			ClientUxClearScreenFadeKind(3);
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}

	if (g_menuPage == kMenuPageThrowLand) {
		if (digit == 0) {
			g_menuPage = kMenuPageWorldHud;
			MenuSubSync();
			g_menuSub = ThrowLandParentSubpageForMenu();
			EngClientCmd("play buttons/button11");
			return true;
		}
		const ThrowLandMenuItem* item = SinglePageMenuItemAt(kThrowLandMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case ThrowLandMenuAction::ToggleEnabled:
			g_optClientThrowLand = !g_optClientThrowLand;
			if (!g_optClientThrowLand) g_throwLandReset.store(true, std::memory_order_relaxed);
			break;
		case ThrowLandMenuAction::CycleStyle:
			g_throwLandStyle = (g_throwLandStyle + 1) % kThrowStyleCount;
			break;
		case ThrowLandMenuAction::CycleRefreshRate:
			g_throwLandHz = ThrowLandCycleRefreshHz(g_throwLandHz);
			break;
		case ThrowLandMenuAction::CycleShowMode:
			g_throwLandOnAttack = !g_throwLandOnAttack;
			g_throwLandReset.store(true, std::memory_order_relaxed);
			break;
		default:
			return true;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}

	return false;
}

bool WorldHudPagesMenuKey(int digit) {
	const auto notice = WorldNoticeMenuTargetForPage(g_menuPage);
	if (g_menuPage == kMenuPageWorldHud || notice.item) {
		if (digit == 0) {
			g_menuPage = notice.item ? kMenuPageWorldHud : 0;
			if (notice.item) g_menuSub = notice.parentSub;
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (notice.item && digit != 1) {
			if (g_menuPage == kMenuPageWorldInteraction && digit == 2) {
				g_worldInteractionStyle = interaction_hud::NextStyle(g_worldInteractionStyle);
				SaveSettings();
				EngClientCmd("play buttons/button14");
				return true;
			}
			const auto badge = WorldNoticeMenuStyleBadge(g_menuPage, digit);
			if (badge != WorldNoticeBadge::Count) {
				g_worldNoticeTextureStyles ^= WorldNoticeBadgeBit(badge);
				SaveSettings();
				EngClientCmd("play buttons/button14");
			}
			return true;
		}
		const WorldHudMenuItem* item = notice.item ? notice.item : WorldHudMenuItemAt(g_menuSub, digit);
		if (!item) return true;
		if (!notice.item && item->targetPage >= 0) {
			g_menuPage = item->targetPage;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		}
		if (item->action == WorldHudMenuAction::ToggleHideAll) {
			g_optHideAllWorldHud = !g_optHideAllWorldHud;
			SaveSettings();
			Log("menu: hideAllWorldHud=%d", g_optHideAllWorldHud ? 1 : 0);
			EngClientCmd("play buttons/button14");
			return true;
		}
		switch (item->action) {
		case WorldHudMenuAction::ToggleTankRockPath:
			TankRockPathSetEnabled(!TankRockPathEnabled());
			break;
		case WorldHudMenuAction::ToggleTeamHud:
			g_optTeamWorldHud = !g_optTeamWorldHud;
			break;
		case WorldHudMenuAction::ToggleWitchKill:
			g_optWorldWitchKill = !g_optWorldWitchKill;
			if (!g_optWorldWitchKill) g_worldWitchNotice = {};
			break;
		case WorldHudMenuAction::ToggleTankKill:
			g_optWorldTankKill = !g_optWorldTankKill;
			if (!g_optWorldTankKill) g_worldTankNotice = {};
			break;
		case WorldHudMenuAction::ToggleRescue:
			g_optWorldRescue = !g_optWorldRescue;
			if (!g_optWorldRescue) g_worldRescueNotice = {};
			if (!g_optWorldRescue && !g_optMateSave) WorldNoticeClearPinTrack();
			break;
		case WorldHudMenuAction::ToggleMeleeSkeet:
			g_optWorldMeleeSkeet = !g_optWorldMeleeSkeet;
			if (!g_optWorldMeleeSkeet) g_worldMeleeSkeetNotice = {};
			break;
		case WorldHudMenuAction::ToggleLevel:
			g_optWorldLevel = !g_optWorldLevel;
			if (!g_optWorldLevel) g_worldLevelNotice = {};
			break;
		case WorldHudMenuAction::ToggleSkeet:
			g_optWorldSkeet = !g_optWorldSkeet;
			if (!g_optWorldSkeet) g_worldSkeetNotice = {};
			break;
		case WorldHudMenuAction::ToggleTongueCut:
			g_optWorldTongueCut = !g_optWorldTongueCut;
			if (!g_optWorldTongueCut) g_worldTongueCutNotice = {};
			break;
		case WorldHudMenuAction::ToggleMeleeCrown:
			g_optWorldMeleeCrown = !g_optWorldMeleeCrown;
			if (!g_optWorldMeleeCrown && g_worldCrownKind == 1) { g_worldCrownNotice = {}; g_worldCrownKind = 0; }
			break;
		case WorldHudMenuAction::ToggleCrown:
			g_optWorldCrown = !g_optWorldCrown;
			if (!g_optWorldCrown && g_worldCrownKind != 1) { g_worldCrownNotice = {}; g_worldCrownKind = 0; }
			break;
		case WorldHudMenuAction::ToggleActionProgress:
			g_optWorldActionProgress = !g_optWorldActionProgress;
			break;
		case WorldHudMenuAction::ToggleBileMark:
			g_optWorldBileMark = !g_optWorldBileMark;
			if (!g_optWorldBileMark) { memset(g_worldBileNotices, 0, sizeof(g_worldBileNotices)); g_worldBileAnyActive = false; }
			break;
		case WorldHudMenuAction::ToggleRockSkeet:
			g_optWorldRockSkeet = !g_optWorldRockSkeet;
			if (!g_optWorldRockSkeet) WorldNoticeClearRockSkeet();
			break;
		case WorldHudMenuAction::ToggleTankSlayer:
			g_optWorldTankSlayer = !g_optWorldTankSlayer;
			if (!g_optWorldTankSlayer) g_worldTankSlayerNotice = {};
			break;
		case WorldHudMenuAction::ToggleWitchStartle:
			g_optWorldWitchStartle = !g_optWorldWitchStartle;
			if (!g_optWorldWitchStartle) {
				memset(g_worldWitchStartleNotice, 0, sizeof(g_worldWitchStartleNotice));
				g_worldWitchStartleAny = false;
			}
			break;
		case WorldHudMenuAction::ToggleBlackWhite:
			g_optWorldBlackWhite = !g_optWorldBlackWhite;
			// The badge is state-driven from the per-teammate gather; nothing to clear.
			break;
		case WorldHudMenuAction::ToggleFriendlyFire:
			g_optWorldFriendlyFire = !g_optWorldFriendlyFire;
			if (!g_optWorldFriendlyFire) g_worldFfNotice = {};
			break;
		case WorldHudMenuAction::ToggleFriendlyFireDamage:
			g_optWorldFriendlyFireDmgNum = !g_optWorldFriendlyFireDmgNum;
			if (!g_optWorldFriendlyFireDmgNum) ClientUxDmgClearKind(true);
			break;
		case WorldHudMenuAction::ToggleHideAll:
		case WorldHudMenuAction::OpenPage:
			return true;
		}
		WorldNoticeClearUnusedTrackers();
		SaveSettings();
		Log("menu: worldHud hp=%d compact=%d dmg=%d ffDmg=%d team=%d stagger=%d witch=%d tank=%d rescue=%d meleeSkeet=%d level=%d skeet=%d tongue=%d meleeCrown=%d crown=%d action=%d bile=%d tankSlayer=%d startle=%d blackWhite=%d",
			g_optClientInfectedHp ? 1 : 0, g_optClientInfectedHpCompact ? 1 : 0, g_optClientDmgNum ? 1 : 0,
			g_optWorldFriendlyFireDmgNum ? 1 : 0,
			g_optTeamWorldHud ? 1 : 0, g_optStaggerHud ? 1 : 0,
			g_optWorldWitchKill ? 1 : 0,
			g_optWorldTankKill ? 1 : 0, g_optWorldRescue ? 1 : 0,
			g_optWorldMeleeSkeet ? 1 : 0, g_optWorldLevel ? 1 : 0,
			g_optWorldSkeet ? 1 : 0, g_optWorldTongueCut ? 1 : 0,
			g_optWorldMeleeCrown ? 1 : 0, g_optWorldCrown ? 1 : 0,
			g_optWorldActionProgress ? 1 : 0, g_optWorldBileMark ? 1 : 0,
			g_optWorldTankSlayer ? 1 : 0, g_optWorldWitchStartle ? 1 : 0,
			g_optWorldBlackWhite ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageInfectedHp) {
		if (digit == 0) {
			g_menuPage = kMenuPageWorldHud;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const InfectedHpMenuItem* item = SinglePageMenuItemAt(kInfectedHpMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case InfectedHpMenuAction::Toggle:
			g_optClientInfectedHp = !g_optClientInfectedHp;
			if (!g_optClientInfectedHp) LocalPlayResetHpLives();
			break;
		case InfectedHpMenuAction::ToggleCompact:
			g_optClientInfectedHpCompact = !g_optClientInfectedHpCompact;
			break;
		default:
			return true;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageStaggerHud) {
		if (digit == 0) {
			g_menuPage = kMenuPageWorldHud;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const StaggerHudMenuItem* item = SinglePageMenuItemAt(kStaggerHudMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case StaggerHudMenuAction::Toggle:
			g_optStaggerHud = !g_optStaggerHud;
			if (!g_optStaggerHud) StaggerHudClear();
			break;
		case StaggerHudMenuAction::CycleStyle:
			g_staggerHudStyle = (g_staggerHudStyle + 1) % 2;
			break;
		default:
			return true;
		}
		SaveSettings();
		Log("menu: staggerHud=%d style=%d", g_optStaggerHud ? 1 : 0, g_staggerHudStyle);
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageWorldTankPredict) {
		if (digit == 0) {
			g_menuPage = kMenuPageWorldHud;
			g_menuSub = WorldTankPredictParentSubpage();
			EngClientCmd("play buttons/button11");
			return true;
		}
		const WorldTankPredictMenuItem* item = SinglePageMenuItemAt(kWorldTankPredictMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case WorldTankPredictMenuAction::ToggleMaster: g_optWorldTankPredict = !g_optWorldTankPredict; break;
		case WorldTankPredictMenuAction::ToggleTimer: g_optWorldTankPredictTimer = !g_optWorldTankPredictTimer; break;
		case WorldTankPredictMenuAction::ToggleFacing: g_optWorldTankPredictFacing = !g_optWorldTankPredictFacing; break;
		case WorldTankPredictMenuAction::ToggleRange: g_optWorldTankPredictRange = !g_optWorldTankPredictRange; break;
		case WorldTankPredictMenuAction::ToggleTarget: g_optWorldTankPredictTarget = !g_optWorldTankPredictTarget; break;
		default: return true;
		}
		if (!WorldTankPredictWanted()) WorldTankPredictClear();
		SaveSettings();
		Log("menu: worldTankPredict=%d timer=%d facing=%d range=%d target=%d",
			g_optWorldTankPredict ? 1 : 0, g_optWorldTankPredictTimer ? 1 : 0,
			g_optWorldTankPredictFacing ? 1 : 0, g_optWorldTankPredictRange ? 1 : 0,
			g_optWorldTankPredictTarget ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return true;
	}
	return false;
}

