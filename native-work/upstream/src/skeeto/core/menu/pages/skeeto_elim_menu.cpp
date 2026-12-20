#include "menu/pages/skeeto_elim_menu.h"
#include "hud/satellite/skeeto_elim_persist.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "hud/satellite/skeeto_hud.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "hud/satellite/skeeto_elim_hud_externs.h"
#include "shared/skeeto_runtime.h"
#include <cstring>

static void SpeedHudResetPos() {
	g_speedAlign = 5;
	g_speedOffX = 0;
	g_speedOffY = 48;
	g_speedAbs = false;
}

static void RoundTimerHudResetPos() {
	g_timerAlign = 4;
	g_timerOffX = 0;
	g_timerOffY = 10;
	g_timerAbs = false;
}

static void ElimHudMenuCycleMode() {
	if (g_elimMode == 0) g_elimMode = 2;
	else if (g_elimMode == 2) g_elimMode = 1;
	else if (g_elimMode == 1) {
		g_elimMode = 3;
		g_elimPersistLoaded.store(true, std::memory_order_release);
		const bool active = g_optElim;
		g_elimPersistActive.store(active, std::memory_order_release);
		g_elimPersistDirty.store(active, std::memory_order_release);
	} else {
		g_elimMode = 0;
		ElimPersistDeactivate();
	}
}

int ElimHudMenuPageCount() {
	return MenuPageCountForItems((int)_countof(kElimHudMenuItems));
}

const wchar_t* ElimHudMenuModeLabel() {
	if (g_elimMode == 3) return UiText(UiId::Text_84853399, L"持久化存储");
	if (g_elimMode == 1) return UiText(UiId::Text_1e490c45, L"章节不重置");
	if (g_elimMode == 2) return UiText(UiId::Text_d9ac0ea8, L"章节重置、团灭清零");
	return UiText(UiId::Text_18dd6f3d, L"章节重置、团灭不清零");
}

bool ElimHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageElimHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (digit < 1 || digit > kMenuItemsPerPage) return false;
	const unsigned index = g_menuSub * kMenuItemsPerPage + digit - 1;
	if (index >= _countof(kElimHudMenuItems)) return false;
	switch (kElimHudMenuItems[index].action) {
	case ElimHudMenuAction::Toggle:
		g_optElim = !g_optElim;
		if (g_elimMode == 3) {
			if (g_optElim) {
				g_elimPersistActive.store(true, std::memory_order_release);
				if (!g_elimPersistLoaded.load(std::memory_order_acquire))
					g_elimPersistLoadPending.store(true, std::memory_order_release);
				else
					g_elimPersistDirty.store(true, std::memory_order_release);
			} else {
				ElimPersistDeactivate();
			}
		}
		WorldNoticeClearUnusedTrackers();
		break;
	case ElimHudMenuAction::CycleMode:
		ElimHudMenuCycleMode();
		break;
	case ElimHudMenuAction::AdjustScale:
		g_elimScale = MenuHudScaleCycle(g_elimScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_elimScale = HudClampScale(g_elimScale);
		break;
	case ElimHudMenuAction::CycleLang:
		g_elimLang = (g_elimLang + 1) % 3;
		ElimHudMarkFontDirty();
		break;
	case ElimHudMenuAction::CyclePreset:
		ElimApplyPreset(g_elimShow == kElimShowAll);
		break;
	case ElimHudMenuAction::OpenLineSettings:
		g_menuPage = kMenuPageElimLines;
		EngClientCmd("play buttons/button14");
		return true;
	case ElimHudMenuAction::ResetCounts:
		ElimResetCounts();
		Log("menu: elim reset");
		EngClientCmd("play buttons/button14");
		return true;
	case ElimHudMenuAction::CycleNumStyle:
		g_elimNumStyle = (g_elimNumStyle + 1) % 3;
		break;
	case ElimHudMenuAction::CycleTankMode:
		g_elimTankMode = g_elimTankMode == 0 ? 1 : 0;
		break;
	case ElimHudMenuAction::ToggleTexture:
		g_elimTexture = !g_elimTexture;
		break;
	default:
		return false;
	}
	ClampElimHud();
	SaveSettings();
	Log("menu: elim=%d mode=%d align=%d ox=%d oy=%d font=%d lang=%d show=%d numStyle=%d tankMode=%d",
		g_optElim ? 1 : 0, g_elimMode, g_elimAlign, g_elimOffX, g_elimOffY, g_elimFont,
		g_elimLang, g_elimShow, g_elimNumStyle, g_elimTankMode);
	EngClientCmd("play buttons/button14");
	return true;
}

bool ElimHudLinesMenuKey(int digit) {
	if (g_menuPage != kMenuPageElimLines) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageElimHud;
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (digit < 1 || digit > kElimLineCount) return false;
	ElimSetLine(digit - 1, !ElimLineOn(digit - 1));
	ClampElimHud();
	SaveSettings();
	Log("menu: elimShow=%d", g_elimShow);
	EngClientCmd("play buttons/button14");
	return true;
}

bool SpeedHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageSpeed) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const InstrumentHudMenuItem* item = SinglePageMenuItemAt(kSpeedMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case InstrumentHudMenuAction::Toggle:
		g_optSpeed = !g_optSpeed;
		break;
	case InstrumentHudMenuAction::AdjustScale:
		g_speedScale = MenuHudScaleCycle(g_speedScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_speedScale = HudClampScale(g_speedScale);
		break;
	case InstrumentHudMenuAction::ToggleTexture:
		g_speedTexture = !g_speedTexture;
		break;
	case InstrumentHudMenuAction::ResetPosition:
		SpeedHudResetPos();
		break;
	default:
		return false;
	}
	ClampSpeedHud();
	SaveSettings();
	Log("menu: speed=%d align=%d ox=%d oy=%d font=%d",
		g_optSpeed ? 1 : 0, g_speedAlign, g_speedOffX, g_speedOffY, g_speedFont);
	EngClientCmd("play buttons/button14");
	return true;
}

bool RoundTimerHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageRoundTimer) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const InstrumentHudMenuItem* item = SinglePageMenuItemAt(kRoundTimerMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case InstrumentHudMenuAction::Toggle:
		g_optTimer = !g_optTimer;
		break;
	case InstrumentHudMenuAction::AdjustScale:
		g_timerScale = MenuHudScaleCycle(g_timerScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_timerScale = HudClampScale(g_timerScale);
		break;
	case InstrumentHudMenuAction::ToggleTexture:
		g_timerTexture = !g_timerTexture;
		break;
	case InstrumentHudMenuAction::ResetPosition:
		RoundTimerHudResetPos();
		break;
	default:
		return false;
	}
	ClampTimerHud();
	SaveSettings();
	Log("menu: timer=%d align=%d ox=%d oy=%d font=%d",
		g_optTimer ? 1 : 0, g_timerAlign, g_timerOffX, g_timerOffY, g_timerFont);
	EngClientCmd("play buttons/button14");
	return true;
}

bool ElimHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageElimHud) return false;
	if (MenuFontAdjustHeld()) {
		g_elimFont = ClampAdd(g_elimFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
		ClampElimHud();
		ElimHudMarkFontDirty();
		SaveSettings();
		Log("menu: elimFont=%d", g_elimFont);
		EngClientCmd("play buttons/button14");
	} else {
		g_elimScale = ClampAdd(g_elimScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_elimScale = HudClampScale(g_elimScale);
		SaveSettings();
	}
	return true;
}

bool SpeedHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageSpeed) return false;
	if (MenuFontAdjustHeld()) {
		g_speedFont = ClampAdd(g_speedFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
		ClampSpeedHud();
		ElimHudInvalidateSpeedTimerFonts();
		SaveSettings();
		Log("menu: speedFont=%d", g_speedFont);
		EngClientCmd("play buttons/button14");
	} else {
		g_speedScale = ClampAdd(g_speedScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_speedScale = HudClampScale(g_speedScale);
		SaveSettings();
	}
	return true;
}

bool RoundTimerHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageRoundTimer) return false;
	if (MenuFontAdjustHeld()) {
		g_timerFont = ClampAdd(g_timerFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
		ClampTimerHud();
		ElimHudInvalidateSpeedTimerFonts();
		SaveSettings();
		Log("menu: timerFont=%d", g_timerFont);
		EngClientCmd("play buttons/button14");
	} else {
		g_timerScale = ClampAdd(g_timerScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_timerScale = HudClampScale(g_timerScale);
		SaveSettings();
	}
	return true;
}
