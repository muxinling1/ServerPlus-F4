#include "menu/pages/skeeto_world_notice_menu.h"
#include "clientux/combat/skeeto_damage_events.h"
#include "hud/world/skeeto_director_phase_hud.h"
#include "hud/world/skeeto_director_phase_hud_externs.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"
#include "settings/skeeto_memory_si_settings.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "shared/skeeto_runtime.h"
#include "hud/satellite/skeeto_si_presence_hud.h"
#include "hud/world/skeeto_tank_notice_hud.h"

int FinaleHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kFinaleHudMenuItems));
}

bool FinaleHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageFinaleHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const PosScaleHudMenuItem* item = SinglePageMenuItemAt(kFinaleHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case PosScaleHudMenuAction::Toggle:
		g_optFinaleRescueHud = !g_optFinaleRescueHud;
		if (!g_optFinaleRescueHud) FinaleRescueHudClear();
		break;
	case PosScaleHudMenuAction::AdjustScale:
		g_finaleHudScale = MenuHudScaleCycle(g_finaleHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_finaleHudScale = HudClampScale(g_finaleHudScale);
		break;
	case PosScaleHudMenuAction::ResetPosition:
		FinaleHudResetPos();
		break;
	default:
		return false;
		break;
	}
	ClampFinaleHud();
	SaveSettings();
	Log("menu: finaleHud=%d ox=%d oy=%d font=%d",
		g_optFinaleRescueHud ? 1 : 0, g_finaleHudOffX, g_finaleHudOffY, g_finaleHudFont);
	EngClientCmd("play buttons/button14");
	return true;
}

bool FinaleHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageFinaleHud) return false;
	if (MenuFontAdjustHeld()) {
		g_finaleHudFont = ClampAdd(g_finaleHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
		FinaleHudInvalidateFont();
		ClampFinaleHud();
		SaveSettings();
	} else {
		g_finaleHudScale = ClampAdd(g_finaleHudScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_finaleHudScale = HudClampScale(g_finaleHudScale);
		SaveSettings();
	}
	return true;
}

// WAVE4_CPP
int DirectorHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kDirectorHudMenuItems));
}

int DirectorPhaseHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kDirectorPhaseHudMenuItems));
}

int WitchStartleHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kWitchStartleHudMenuItems));
}

int TankSpawnNoticeMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kTankSpawnNoticeMenuItems));
}

int TankRockNoticeMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kTankRockNoticeMenuItems));
}

int SiPresenceHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kSiPresenceHudMenuItems));
}

int TankTargetHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kTankTargetHudMenuItems));
}

int DamageSourceHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kDamageSourceHudMenuItems));
}

int FriendlyFireHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kFriendlyFireHudMenuItems));
}

int SiAggroHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kSiAggroHudMenuItems));
}

int WitchRageHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kWitchRageHudMenuItems));
}

int BossDmgBoardHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kBossDmgBoardHudMenuItems));
}

int IgniteHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kIgniteHudMenuItems));
}

int WitchHpHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kWitchHpHudMenuItems));
}

static bool DirectorHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageDirectorHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const DirectorHudMenuItem* item = SinglePageMenuItemAt(kDirectorHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case DirectorHudMenuAction::Toggle:
			g_optCustomDirectorHud = !g_optCustomDirectorHud;
			Log("menu: customDirectorHud=%d", g_optCustomDirectorHud ? 1 : 0);
			SaveSettings();
			EngClientCmd("play buttons/button14");
			return true;
		case DirectorHudMenuAction::ResetPosition:
			DirHudResetPos();
			SaveSettings();
			Log("menu: dirhud pos reset");
			EngClientCmd("play buttons/button14");
			return true;
		default:
			return true;
		}
	
	return false;
}

static bool DirectorPhaseHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageDirectorPhaseHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const DirectorPhaseHudMenuItem* item = SinglePageMenuItemAt(kDirectorPhaseHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case DirectorPhaseHudMenuAction::Toggle:
			g_optDirectorPhaseHud = !g_optDirectorPhaseHud;
			DirectorPhaseHudReset();
			break;
		case DirectorPhaseHudMenuAction::CycleMode:
			g_dirPhaseHudMode = (g_dirPhaseHudMode == 2) ? 1 : 2;
			break;
		case DirectorPhaseHudMenuAction::AdjustScale:
			g_dirPhaseHudScale = MenuCycleStep(g_dirPhaseHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case DirectorPhaseHudMenuAction::CycleFont:
			g_dirPhaseHudFont = MenuCycleStep(g_dirPhaseHudFont, kHudFontMin, kHudFontMax, kHudFontStep);
			g_dirPhaseFontId = 0;
			break;
		case DirectorPhaseHudMenuAction::ResetPosition:
			DirectorPhaseHudResetPos();
			break;
		default:
			return true;
		}
		ClampDirectorPhaseHud();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool WitchStartleHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageWitchStartleHud) return false;
		if (digit == 0) { g_menuPage = 11; EngClientCmd("play buttons/button11"); return true; }
		const WitchStartleHudMenuItem* item = SinglePageMenuItemAt(kWitchStartleHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case WitchStartleHudMenuAction::Toggle:
			g_optWitchStartleHud = !g_optWitchStartleHud;
			if (!g_optWitchStartleHud) WitchStartleHudClear();
			break;
		case WitchStartleHudMenuAction::AdjustScale:
			g_witchStartleHudScale = MenuCycleStep(g_witchStartleHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			g_witchStartleHudScale = HudClampScale(g_witchStartleHudScale);
			break;
		case WitchStartleHudMenuAction::CycleFont:
			g_witchStartleHudFont = MenuCycleStep(g_witchStartleHudFont, kHudFontMin, kHudFontMax, kHudFontStep);
			WitchStartleHudInvalidateFont();
			break;
		case WitchStartleHudMenuAction::ResetPosition:
			WitchStartleHudResetPos();
			Log("menu: witch startle pos reset");
			break;
		default:
			return true;
		}
		ClampWitchStartleHud();
		SaveSettings();
		Log("menu: witchStartleHud=%d ox=%d oy=%d font=%d",
			g_optWitchStartleHud ? 1 : 0, g_witchStartleHudOffX, g_witchStartleHudOffY,
			g_witchStartleHudFont);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool TankSpawnNoticeMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageTankSpawnNotice) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const TankSpawnNoticeMenuItem* item = SinglePageMenuItemAt(kTankSpawnNoticeMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case TankSpawnNoticeMenuAction::ToggleTank:
			TankNoticeToggleTank();
			break;
		case TankSpawnNoticeMenuAction::ToggleHorde:
			TankNoticeToggleHorde();
			break;
		case TankSpawnNoticeMenuAction::AdjustScale:
			TankNoticeSetScale(HudClampScale(MenuCycleStep(TankNoticeMenuState().scale, kHudScaleMin, kHudScaleMax, kHudScaleStep)));
			break;
		case TankSpawnNoticeMenuAction::CycleFont:
			TankNoticeSetFont(MenuCycleStep(TankNoticeMenuState().font, kHudFontMin, kHudFontMax, kHudFontStep));
			TankNoticeHudInvalidateFont();
			break;
		case TankSpawnNoticeMenuAction::ResetPosition:
			TankNoticeHudResetPos();
			Log("menu: tank notice pos reset");
			break;
		default:
			return true;
		}
		ClampTankNoticeHud();
		SaveSettings();
		const auto tankNotice = TankNoticeMenuState();
		Log("menu: tankNotice=%d hordeNotice=%d ox=%d oy=%d font=%d",
			TankNoticeTankEnabled() ? 1 : 0, TankNoticeHordeEnabled() ? 1 : 0,
			tankNotice.offX, tankNotice.offY, tankNotice.font);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool TankRockNoticeMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageTankRockNotice) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const TankRockNoticeMenuItem* item = SinglePageMenuItemAt(kTankRockNoticeMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case TankRockNoticeMenuAction::Toggle:
			g_optTankRockNotice = !g_optTankRockNotice;
			if (!g_optTankRockNotice) TankRockNoticeClear();
			break;
		case TankRockNoticeMenuAction::CycleDuration: {
			static const int kMs[] = { 1200, 1800, 2200, 2800, 3500 };
			int cur = 2;
			for (int i = 0; i < 5; ++i) if (kMs[i] == g_tankRockNoticeMs) { cur = i; break; }
			g_tankRockNoticeMs = kMs[(cur + 1) % 5];
			break;
		}
		case TankRockNoticeMenuAction::AdjustScale:
			g_tankRockNoticeHudScale = MenuCycleStep(g_tankRockNoticeHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			g_tankRockNoticeHudScale = HudClampScale(g_tankRockNoticeHudScale);
			break;
		case TankRockNoticeMenuAction::CycleFont:
			g_tankRockNoticeHudFont = MenuCycleStep(g_tankRockNoticeHudFont, kHudFontMin, kHudFontMax, kHudFontStep);
			TankRockNoticeHudInvalidateFont();
			break;
		case TankRockNoticeMenuAction::ResetPosition:
			TankRockNoticeHudResetPos();
			Log("menu: tank rock notice pos reset");
			break;
		default:
			return true;
		}
		ClampTankRockNoticeHud();
		SaveSettings();
		Log("menu: tankRockNotice=%d ms=%d ox=%d oy=%d font=%d",
			g_optTankRockNotice ? 1 : 0, g_tankRockNoticeMs,
			g_tankRockNoticeHudOffX, g_tankRockNoticeHudOffY, g_tankRockNoticeHudFont);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static void ResetUnusedPresenceSamples() {
	if (!g_optSiPresenceTotal && !g_optSiPresenceSmoker && !g_optSiPresenceCommon
		&& !g_bossPresence.tank && !g_bossPresence.witch)
		SiPresenceHudRequestReset();
}

static bool SiPresenceHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageSiPresenceHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const SiPresenceHudMenuItem* item = SinglePageMenuItemAt(kSiPresenceHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case SiPresenceHudMenuAction::ToggleTotal:
			g_optSiPresenceTotal = !g_optSiPresenceTotal;
			break;
		case SiPresenceHudMenuAction::ToggleSmoker:
			g_optSiPresenceSmoker = !g_optSiPresenceSmoker;
			break;
		case SiPresenceHudMenuAction::ToggleCommon:
			g_optSiPresenceCommon = !g_optSiPresenceCommon;
			break;
		case SiPresenceHudMenuAction::AdjustScale:
			g_siPresenceHudScale = MenuCycleStep(g_siPresenceHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case SiPresenceHudMenuAction::ResetPosition:
			g_siPresenceHudAlign = 4;
			g_siPresenceHudAbs = false;
			g_siPresenceHudOffX = 0;
			g_siPresenceHudOffY = 86;
			break;
		default:
			return true;
		}
		ResetUnusedPresenceSamples();
		ClampSiPresenceHud();
		SaveSettings();
		Log("menu: siPresence total=%d smoker=%d common=%d ox=%d oy=%d font=%d scale=%d",
			g_optSiPresenceTotal ? 1 : 0, g_optSiPresenceSmoker ? 1 : 0, g_optSiPresenceCommon ? 1 : 0,
			g_siPresenceHudOffX, g_siPresenceHudOffY,
			g_siPresenceHudFont, g_siPresenceHudScale);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool TankTargetHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageTankTargetHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const TankTargetHudMenuItem* item = SinglePageMenuItemAt(kTankTargetHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case TankTargetHudMenuAction::Toggle:
			g_optTankTargetHud = !g_optTankTargetHud;
			break;
		case TankTargetHudMenuAction::AdjustScale:
			g_tankTargetHudScale = MenuCycleStep(g_tankTargetHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case TankTargetHudMenuAction::ResetPosition:
			TankTargetHudResetPos();
			break;
		default:
			return true;
		}
		TankTargetHudClamp();
		SaveSettings();
		Log("menu: tankTargetHud=%d scale=%d font=%d pos=%d,%d",
			g_optTankTargetHud ? 1 : 0, g_tankTargetHudScale, g_tankTargetHudFont,
			g_tankTargetHudOffX, g_tankTargetHudOffY);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool DamageSourceHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageDamageSourceHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const DamageSourceHudMenuItem* item = SinglePageMenuItemAt(kDamageSourceHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case DamageSourceHudMenuAction::Toggle:
			g_optDamageSourceHud = !g_optDamageSourceHud;
			if (!g_optDamageSourceHud) DamageSourceHudClear();
			break;
		case DamageSourceHudMenuAction::CycleMode:
			g_damageSourceHudMode = g_damageSourceHudMode == 0 ? 1 : 0;
			DamageSourceHudClear();
			break;
		case DamageSourceHudMenuAction::AdjustScale:
			g_damageSourceHudScale = MenuCycleStep(g_damageSourceHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case DamageSourceHudMenuAction::ResetPosition:
			DamageSourceHudResetPos();
			break;
		default:
			return true;
		}
		DamageSourceHudClamp();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool FriendlyFireHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageFriendlyFireHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const FriendlyFireHudMenuItem* item = SinglePageMenuItemAt(kFriendlyFireHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case FriendlyFireHudMenuAction::Toggle:
			g_optFriendlyFireHud = !g_optFriendlyFireHud;
			if (!g_optFriendlyFireHud) FriendlyFireHudClear();
			break;
		case FriendlyFireHudMenuAction::Scope:
			g_friendlyFireHudAll = !g_friendlyFireHudAll;
			FriendlyFireHudClear();
			break;
		case FriendlyFireHudMenuAction::ReverseCompat:
			g_optFriendlyFireReverseCompat = !g_optFriendlyFireReverseCompat;
			break;
		case FriendlyFireHudMenuAction::AdjustScale:
			g_friendlyFireHudScale = MenuCycleStep(g_friendlyFireHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case FriendlyFireHudMenuAction::ResetPosition:
			FriendlyFireHudResetPos();
			break;
		default:
			return true;
		}
		FriendlyFireHudClamp();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool SiAggroHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageSiAggroHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const SiAggroHudMenuItem* item = SinglePageMenuItemAt(kSiAggroHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case SiAggroHudMenuAction::Toggle:
			g_optSiAggroHud = !g_optSiAggroHud;
			if (!g_optSiAggroHud) SiAggroHudClear();
			break;
		case SiAggroHudMenuAction::AdjustScale:
			g_siAggroHudScale = MenuCycleStep(g_siAggroHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case SiAggroHudMenuAction::ResetPosition:
			SiAggroHudResetPos();
			break;
		default:
			return true;
		}
		SiAggroHudClamp();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool WitchRageHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageWitchRageHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const WitchRageHudMenuItem* item = SinglePageMenuItemAt(kWitchRageHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case WitchRageHudMenuAction::Toggle:
			g_optWitchRageHud = !g_optWitchRageHud;
			if (!g_optWitchRageHud) WitchRageHudClear();
			break;
		case WitchRageHudMenuAction::ToggleWander:
			g_witchRageHudWander = !g_witchRageHudWander;
			break;
		case WitchRageHudMenuAction::AdjustScale:
			g_witchRageHudScale = MenuCycleStep(g_witchRageHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case WitchRageHudMenuAction::ResetPosition:
			WitchRageHudResetPos();
			break;
		default:
			return true;
		}
		WitchRageHudClamp();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool BossDmgBoardHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageBossDmgBoardHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const BossDmgBoardHudMenuItem* item = SinglePageMenuItemAt(kBossDmgBoardHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case BossDmgBoardHudMenuAction::Toggle:
			g_optBossDmgBoardHud = !g_optBossDmgBoardHud;
			BossDmgBoardClear(); // re-baseline on the next Paint after toggling
			break;
		case BossDmgBoardHudMenuAction::AdjustScale:
			g_bossDmgBoardHudScale = MenuCycleStep(g_bossDmgBoardHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case BossDmgBoardHudMenuAction::ResetPosition:
			BossDmgBoardResetPos();
			break;
		default:
			return true;
		}
		BossDmgBoardClamp();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool IgniteHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageIgniteHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const IgniteHudMenuItem* item = SinglePageMenuItemAt(kIgniteHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case IgniteHudMenuAction::Toggle:
			g_optIgniteHud = !g_optIgniteHud;
			if (!g_optIgniteHud) IgniteHudClear();
			break;
		case IgniteHudMenuAction::AdjustScale:
			g_igniteHudScale = MenuCycleStep(g_igniteHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case IgniteHudMenuAction::ResetPosition:
			IgniteHudResetPos();
			break;
		default:
			return true;
		}
		IgniteHudClamp();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool WitchHpHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageWitchHpHud) return false;
		if (digit == 0) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const WitchHpHudMenuItem* item = SinglePageMenuItemAt(kWitchHpHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case WitchHpHudMenuAction::Toggle:
			g_optWitchHpHud = !g_optWitchHpHud;
			if (!g_optWitchHpHud) WitchHpHudClear();
			break;
		case WitchHpHudMenuAction::AdjustScale:
			g_witchHpHudScale = MenuCycleStep(g_witchHpHudScale,
				kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case WitchHpHudMenuAction::ResetPosition:
			WitchHpHudResetPos();
			break;
		default:
			return true;
		}
		WitchHpHudClamp();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

bool WorldNoticeHudMenuKey(int digit) {
	if (DirectorHudMenuKeyImpl(digit)) return true;
	if (DirectorPhaseHudMenuKeyImpl(digit)) return true;
	if (WitchStartleHudMenuKeyImpl(digit)) return true;
	if (TankSpawnNoticeMenuKeyImpl(digit)) return true;
	if (TankRockNoticeMenuKeyImpl(digit)) return true;
	if (g_menuPage == kMenuPageBossPresenceHud) {
		auto& boss = g_bossPresence;
		if (!digit) {
			g_menuPage = 11;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const auto* item = SinglePageMenuItemAt(kBossPresenceMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case BossPresenceAction::Tank: boss.tank = !boss.tank; break;
		case BossPresenceAction::Witch: boss.witch = !boss.witch; break;
		case BossPresenceAction::Scale:
			boss.scale = MenuCycleStep(boss.scale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case BossPresenceAction::Reset:
			boss.absolute = false;
			boss.x = 0;
			boss.y = BossPresenceSettings{}.y;
			break;
		default: return false;
		}
		ResetUnusedPresenceSamples();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (SiPresenceHudMenuKeyImpl(digit)) return true;
	if (TankTargetHudMenuKeyImpl(digit)) return true;
	if (DamageSourceHudMenuKeyImpl(digit)) return true;
	if (FriendlyFireHudMenuKeyImpl(digit)) return true;
	if (SiAggroHudMenuKeyImpl(digit)) return true;
	if (WitchRageHudMenuKeyImpl(digit)) return true;
	if (BossDmgBoardHudMenuKeyImpl(digit)) return true;
	if (IgniteHudMenuKeyImpl(digit)) return true;
	if (WitchHpHudMenuKeyImpl(digit)) return true;
	return false;
}

static void MenuBumpHudScaleLocal(int* scale, int delta) {
	if (!scale) return;
	*scale = ClampAdd(*scale, delta, kHudScaleMin, kHudScaleMax);
	*scale = HudClampScale(*scale);
	SaveSettings();
}

static bool DirectorHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageDirectorHud) return false;

		if (MenuFontAdjustHeld()) {
			g_dirHudFont = ClampAdd(g_dirHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			g_dirFont = 0;
			HudClampFont(&g_dirHudFont);
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_dirHudScale, dir * kHudScaleStep);
		return true;
}

static bool DirectorPhaseHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageDirectorPhaseHud) return false;

		if (MenuFontAdjustHeld()) {
			g_dirPhaseHudFont = ClampAdd(g_dirPhaseHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			DirectorPhaseHudInvalidateFont();
			ClampDirectorPhaseHud();
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_dirPhaseHudScale, dir * kHudScaleStep);
		return true;
}

static bool WitchStartleHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageWitchStartleHud) return false;

		if (MenuFontAdjustHeld()) {
			g_witchStartleHudFont = ClampAdd(g_witchStartleHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			WitchStartleHudInvalidateFont();
			ClampWitchStartleHud();
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_witchStartleHudScale, dir * kHudScaleStep);
		return true;
}

static bool TankSpawnNoticeMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageTankSpawnNotice) return false;

		if (MenuFontAdjustHeld()) {
			TankNoticeSetFont(ClampAdd(TankNoticeMenuState().font, dir * kHudFontStep, kHudFontMin, kHudFontMax));
			TankNoticeHudInvalidateFont();
			ClampTankNoticeHud();
			SaveSettings();
		} else {
			TankNoticeSetScale(HudClampScale(ClampAdd(TankNoticeMenuState().scale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax)));
			SaveSettings();
		}
		return true;
}

static bool TankRockNoticeMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageTankRockNotice) return false;

		if (MenuFontAdjustHeld()) {
			g_tankRockNoticeHudFont = ClampAdd(g_tankRockNoticeHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			TankRockNoticeHudInvalidateFont();
			ClampTankRockNoticeHud();
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_tankRockNoticeHudScale, dir * kHudScaleStep);
		return true;
}

static bool SiPresenceHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageSiPresenceHud) return false;

		if (MenuFontAdjustHeld()) {
			g_siPresenceHudFont = ClampAdd(g_siPresenceHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			g_siPresenceHudLayoutFont = g_siPresenceHudFont;
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_siPresenceHudScale, dir * kHudScaleStep);
		return true;
}

static bool TankTargetHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageTankTargetHud) return false;

		if (MenuFontAdjustHeld()) {
			g_tankTargetHudFont = ClampAdd(g_tankTargetHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			TankTargetHudClamp();
			SaveSettings();
		} else {
			MenuBumpHudScaleLocal(&g_tankTargetHudScale, dir * kHudScaleStep);
			TankTargetHudClamp();
		}
		return true;
}

static bool DamageSourceHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageDamageSourceHud) return false;

		if (MenuFontAdjustHeld()) {
			g_damageSourceHudFont = ClampAdd(g_damageSourceHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			DamageSourceHudClamp();
			SaveSettings();
		} else {
			MenuBumpHudScaleLocal(&g_damageSourceHudScale, dir * kHudScaleStep);
			DamageSourceHudClamp();
		}
		return true;
}

static bool FriendlyFireHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageFriendlyFireHud) return false;

		MenuBumpHudScaleLocal(&g_friendlyFireHudScale, dir * kHudScaleStep);
		FriendlyFireHudClamp();
		return true;
}

static bool SiAggroHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageSiAggroHud) return false;

		if (MenuFontAdjustHeld()) {
			g_siAggroHudFont = ClampAdd(g_siAggroHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			SiAggroHudClamp();
			SaveSettings();
		} else {
			MenuBumpHudScaleLocal(&g_siAggroHudScale, dir * kHudScaleStep);
			SiAggroHudClamp();
		}
		return true;
}

static bool WitchRageHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageWitchRageHud) return false;

		if (MenuFontAdjustHeld()) {
			g_witchRageHudFont = ClampAdd(g_witchRageHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			WitchRageHudClamp();
			SaveSettings();
		} else {
			MenuBumpHudScaleLocal(&g_witchRageHudScale, dir * kHudScaleStep);
			WitchRageHudClamp();
		}
		return true;
}

static bool BossDmgBoardHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageBossDmgBoardHud) return false;

		if (MenuFontAdjustHeld()) {
			g_bossDmgBoardHudFont = ClampAdd(g_bossDmgBoardHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			BossDmgBoardClamp();
			SaveSettings();
		} else {
			MenuBumpHudScaleLocal(&g_bossDmgBoardHudScale, dir * kHudScaleStep);
			BossDmgBoardClamp();
		}
		return true;
}

static bool IgniteHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageIgniteHud) return false;

		if (MenuFontAdjustHeld()) {
			g_igniteHudFont = ClampAdd(g_igniteHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			IgniteHudClamp();
			SaveSettings();
		} else {
			MenuBumpHudScaleLocal(&g_igniteHudScale, dir * kHudScaleStep);
			IgniteHudClamp();
		}
		return true;
}

static bool WitchHpHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageWitchHpHud) return false;

		if (MenuFontAdjustHeld()) {
			g_witchHpHudFont = ClampAdd(g_witchHpHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			WitchHpHudClamp();
			SaveSettings();
		} else {
			MenuBumpHudScaleLocal(&g_witchHpHudScale, dir * kHudScaleStep);
			WitchHpHudClamp();
		}
		return true;
}



bool WorldNoticeHudMenuAdjust(int dir) {
	if (DirectorHudMenuAdjustImpl(dir)) return true;
	if (DirectorPhaseHudMenuAdjustImpl(dir)) return true;
	if (WitchStartleHudMenuAdjustImpl(dir)) return true;
	if (TankSpawnNoticeMenuAdjustImpl(dir)) return true;
	if (TankRockNoticeMenuAdjustImpl(dir)) return true;
	if (g_menuPage == kMenuPageBossPresenceHud) {
		auto& boss = g_bossPresence;
		if (MenuFontAdjustHeld()) {
			boss.font = ClampAdd(boss.font, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			SaveSettings();
		} else MenuBumpHudScaleLocal(&boss.scale, dir * kHudScaleStep);
		return true;
	}
	if (SiPresenceHudMenuAdjustImpl(dir)) return true;
	if (TankTargetHudMenuAdjustImpl(dir)) return true;
	if (DamageSourceHudMenuAdjustImpl(dir)) return true;
	if (FriendlyFireHudMenuAdjustImpl(dir)) return true;
	if (SiAggroHudMenuAdjustImpl(dir)) return true;
	if (WitchRageHudMenuAdjustImpl(dir)) return true;
	if (BossDmgBoardHudMenuAdjustImpl(dir)) return true;
	if (IgniteHudMenuAdjustImpl(dir)) return true;
	if (WitchHpHudMenuAdjustImpl(dir)) return true;
	return false;
}

