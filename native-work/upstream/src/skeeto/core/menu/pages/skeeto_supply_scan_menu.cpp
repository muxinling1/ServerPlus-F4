#include "menu/pages/skeeto_supply_scan_menu.h"
#include "shared/skeeto_client_perf_types.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "bus/skeeto_proxy_bridge.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/helpers/skeeto_engine_helpers.h"

static int CycleWrapDir(int v, int lo, int hi, int dir) {
	if (hi < lo) return v;
	if (v < lo || v > hi) v = lo;
	int span = hi - lo + 1;
	int rel = v - lo;
	rel = (rel + (dir >= 0 ? dir : span + dir)) % span;
	return lo + rel;
}

int g_supplyScanFilterCat = -1;
int g_supplyScanSel = 1;

int SupplyScanCatKindCount(int cat) {
	int count = 0;
	for (const auto& kind : kSupplyScanKinds)
		if (kind.cat == cat) ++count;
	return count;
}

const SupplyScanKindDef* SupplyScanFilterKindAt(int cat, int itemIndex) {
	int seen = 0;
	for (const auto& kind : kSupplyScanKinds) {
		if (kind.cat != cat) continue;
		if (seen == itemIndex) return &kind;
		++seen;
	}
	return nullptr;
}

int SupplyScanFilterPageCount() {
	if (g_supplyScanFilterCat < 0 || g_supplyScanFilterCat > 4) return 1;
	const int rows = 1 + SupplyScanCatKindCount(g_supplyScanFilterCat);
	return (rows + kMenuItemsPerPage - 1) / kMenuItemsPerPage;
}

bool SupplyScanMenuAdjust(int direction) {
	if (g_menuPage == kMenuPageSupplyScanHud) {
		if (MenuShiftHeldBridge()) {
			g_supplyScanHudFont = ClampAdd(g_supplyScanHudFont, direction * kHudFontStep, kHudFontMin, kHudFontMax);
			ClampSupplyScanHud();
			SaveSettings();
		} else {
			extern void MenuBumpHudScaleBridge(int* scale, int delta);
			MenuBumpHudScaleBridge(&g_supplyScanHudScale, direction * kHudScaleStep);
		}
		return true;
	}
	if (!g_menuVisible || g_menuPage != kMenuPageSupplyScan) return false;
	if (g_supplyScanSel < 0 || g_supplyScanSel >= SupplyScanMenuCount()) return false;
	const int step = direction < 0 ? -1 : 1;
	switch (kSupplyScanMenuItems[g_supplyScanSel].action) {
	case SupplyScanMenuAction::AdjustRadius: {
		const int next = ClampAdd(g_supplyScanRadius, step * 200, 400, 3200);
		if (next == g_supplyScanRadius) return true;
		g_supplyScanRadius = next;
		break;
	}
	case SupplyScanMenuAction::AdjustHold: {
		const int next = ClampAdd(g_supplyScanHoldSec, step, 1, 15);
		if (next == g_supplyScanHoldSec) return true;
		g_supplyScanHoldSec = next;
		break;
	}
	case SupplyScanMenuAction::AdjustLimit: {
		const int next = ClampAdd(g_supplyScanSlotLimit, step * 32, kSupplyScanSlotMin, kSupplyScanSlotMax);
		if (next == g_supplyScanSlotLimit) return true;
		g_supplyScanSlotLimit = next;
		break;
	}
	case SupplyScanMenuAction::ColorHealth:
	case SupplyScanMenuAction::ColorAmmo:
	case SupplyScanMenuAction::ColorThrow:
	case SupplyScanMenuAction::ColorWeapon: {
		const int which = (int)kSupplyScanMenuItems[g_supplyScanSel].action - (int)SupplyScanMenuAction::ColorHealth;
		const int next = CycleWrapDir(g_supplyScanColor[which], 0, kAcidOutlineColorCount - 1, step);
		if (next == g_supplyScanColor[which]) return true;
		g_supplyScanColor[which] = next;
		break;
	}
	default:
		return false;
	}
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

bool SupplyScanMenuKey(int digit) {
	if (g_menuPage == kMenuPageClientPerf) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript;
			g_menuSub = 2;
			g_menuPagePrev = kMenuPageSkeetoScript;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const ClientPerfMenuItem* item = ClientPerfMenuItemAt(digit);
		if (!item) return true;
		const int group = ClientPerfGroupFromAction(item->action);
		if (item->action == ClientPerfMenuAction::ToggleListenNet && !ListenDetectHost()) {
			EngClientCmd("play buttons/button10");
			return true;
		}
		g_optClientPerf[group] = !g_optClientPerf[group];
		g_clientPerfDirty = true;
		ClientPerfPump();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageSupplyScan) {
		if (digit == 0) {
			g_menuPage = kMenuPageSkeetoScript;
			g_menuSub = 2;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const SupplyScanMenuItem* item = SupplyScanMenuItemAt(g_menuSub, digit);
		if (!item) return true;
		if (SupplyScanAdjustable(item->action)) {
			g_supplyScanSel = g_menuSub * kMenuItemsPerPage + digit - 1;
			EngClientCmd("play buttons/button14");
			return true;
		}
		switch (item->action) {
		case SupplyScanMenuAction::Toggle:
			g_optSupplyScan = !g_optSupplyScan;
			if (!g_optSupplyScan) g_supplyScanRelease = true;
			break;
		case SupplyScanMenuAction::ToggleSound:
			g_optSupplyScanSound = !g_optSupplyScanSound;
			break;
		case SupplyScanMenuAction::ToggleFx:
			g_optSupplyScanFx = !g_optSupplyScanFx;
			break;
		case SupplyScanMenuAction::OpenFilter:
			g_supplyScanFilterCat = -1;
			g_menuPage = kMenuPageSupplyScanFilter;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		case SupplyScanMenuAction::OpenHud:
			g_menuPage = kMenuPageSupplyScanHud;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		default:
			return true;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageSupplyScanFilter) {
		if (digit == 0) {
			if (g_supplyScanFilterCat >= 0) {
				g_supplyScanFilterCat = -1;
				g_menuSub = 0;
			} else {
				g_menuPage = kMenuPageSupplyScan;
				g_menuSub = 1;
			}
			EngClientCmd("play buttons/button11");
			return true;
		}
		if (g_supplyScanFilterCat < 0) {
			if (digit < 1 || digit > (int)_countof(kSupplyScanFilterCatItems)) return true;
			g_supplyScanFilterCat = kSupplyScanFilterCatItems[digit - 1].cat;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		}
		const int rows = 1 + SupplyScanCatKindCount(g_supplyScanFilterCat);
		const int row = g_menuSub * kMenuItemsPerPage + digit - 1;
		if (row < 0 || row >= rows) return true;
		if (row == 0)
			g_supplyScanCatGate ^= 1u << g_supplyScanFilterCat;
		else {
			const SupplyScanKindDef* def = SupplyScanFilterKindAt(g_supplyScanFilterCat, row - 1);
			if (!def) return true;
			g_supplyScanFilter ^= 1ull << (int)(def - kSupplyScanKinds);
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageSupplyScanHud) {
		if (digit == 0) {
			g_menuPage = kMenuPageSupplyScan;
			g_menuSub = 1;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const SupplyScanHudMenuItem* item = SinglePageMenuItemAt(kSupplyScanHudMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case SupplyScanHudMenuAction::Toggle:
			g_optSupplyScanHud = !g_optSupplyScanHud;
			if (!g_optSupplyScanHud) g_supplyScanHudLive = false;
			break;
		case SupplyScanHudMenuAction::AdjustScale:
			g_supplyScanHudScale = CycleStepBridge(g_supplyScanHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			break;
		case SupplyScanHudMenuAction::ResetPosition:
			SupplyScanHudResetPos();
			break;
		default:
			return true;
		}
		ClampSupplyScanHud();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	return false;
}