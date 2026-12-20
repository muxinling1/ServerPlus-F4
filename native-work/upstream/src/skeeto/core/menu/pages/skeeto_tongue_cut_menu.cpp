#include "menu/pages/skeeto_tongue_cut_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"

int TongueCutHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kTongueCutHudMenuItems));
}

static bool TongueCutHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageTongueCutHud) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageSkeetoScript;
		g_menuSub = 1;
		g_menuPagePrev = kMenuPageSkeetoScript;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const TongueCutHudMenuItem* item = SinglePageMenuItemAt(kTongueCutHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case TongueCutHudMenuAction::Toggle:
		g_optClientTongueCutHud = !g_optClientTongueCutHud;
		TongueCutHudClear();
		break;
	case TongueCutHudMenuAction::ToggleReady:
		g_tongueCutReady = !g_tongueCutReady;
		break;
	case TongueCutHudMenuAction::ToggleResult:
		g_tongueCutResult = !g_tongueCutResult;
		if (!g_tongueCutResult) TongueCutHudDropResult();
		break;
	case TongueCutHudMenuAction::ToggleNetComp:
		g_tongueCutNetComp = !g_tongueCutNetComp;
		break;
	case TongueCutHudMenuAction::SelectAdjOffset:
		g_tongueCutAdjSel = 0;
		break;
	case TongueCutHudMenuAction::SelectAdjFlash:
		g_tongueCutAdjSel = 1;
		break;
	case TongueCutHudMenuAction::CycleStyle:
		g_tongueCutStyle = g_tongueCutStyle ? 0 : 1;
		break;
	case TongueCutHudMenuAction::SelectAdjScale:
		g_tongueCutAdjSel = 2;
		break;
	case TongueCutHudMenuAction::ResetPosition:
		TongueCutHudResetPos();
		break;
	default:
		return false;
	}
	ClampTongueCutHud();
	SaveSettings();
	Log("menu: tongueCut on=%d ready=%d result=%d netComp=%d sel=%d style=%d",
		g_optClientTongueCutHud ? 1 : 0, g_tongueCutReady ? 1 : 0, g_tongueCutResult ? 1 : 0,
		g_tongueCutNetComp ? 1 : 0, g_tongueCutAdjSel, g_tongueCutStyle);
	EngClientCmd("play buttons/button14");
	return true;
}

bool TongueCutHudMenuKey(int digit) {
	return TongueCutHudMenuKeyImpl(digit);
}

bool TongueCutHudMenuAdjust(int dir) {
	if (!g_menuVisible || g_menuPage != kMenuPageTongueCutHud) return false;
	if (g_tongueCutAdjSel == 0)
		g_tongueCutOffsetMs = ClampAdd(g_tongueCutOffsetMs, dir * 10, -300, 300);
	else if (g_tongueCutAdjSel == 1)
		g_tongueCutFlashMs = ClampAdd(g_tongueCutFlashMs, dir * 10, 100, 600);
	else
		g_tongueCutScale = ClampAdd(g_tongueCutScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
	ClampTongueCutHud();
	SaveSettings();
	Log("menu: tongueCut sel=%d offset=%d flash=%d scale=%d",
		g_tongueCutAdjSel, g_tongueCutOffsetMs, g_tongueCutFlashMs, g_tongueCutScale);
	EngClientCmd("play buttons/button14");
	return true;
}