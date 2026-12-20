#include "menu/pages/skeeto_overlay_hud_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_hub_menu_externs.h"

static const OverlayHudRootMenuItem kOverlayHudRootMenuItems[] = {
	{ OverlayHudRootAction::OpenAmmoArc, kMenuPageOverlayAmmo, UiId::OverlayHudAmmoEntry, L"[1] 弹药弧 【进入设置】",
		{ g_overlayHudSettings.ammo.enabled, g_overlayHudSettings.ammo.scale, g_overlayHudSettings.ammo.offsetX,
			g_overlayHudSettings.ammo.offsetY, kOverlayHudAmmoSize },
		kOverlayAmmoEditItems, OverlayHudEditItemCount(kOverlayAmmoEditItems) },
	{ OverlayHudRootAction::OpenReloadRing, kMenuPageOverlayReload, UiId::OverlayHudReloadEntry, L"[2] 换弹环 【进入设置】",
		{ g_overlayHudSettings.reload.enabled, g_overlayHudSettings.reload.size, g_overlayHudSettings.reload.offsetX,
			g_overlayHudSettings.reload.offsetY, kOverlayHudRingSize },
		kOverlayReloadEditItems, OverlayHudEditItemCount(kOverlayReloadEditItems) },
	{ OverlayHudRootAction::OpenFireGate, kMenuPageOverlayFireGate, UiId::OverlayHudFireEntry, L"[3] 换弹 / 开火后摇环 【进入设置】",
		{ g_overlayHudSettings.fire.enabled, g_overlayHudSettings.fire.size, g_overlayHudSettings.fire.offsetX,
			g_overlayHudSettings.fire.offsetY, kOverlayHudRingSize },
		kOverlayFireEditItems, OverlayHudEditItemCount(kOverlayFireEditItems) },
};

int OverlayHudRootMenuItemCount() {
	return static_cast<int>(sizeof(kOverlayHudRootMenuItems) / sizeof(kOverlayHudRootMenuItems[0]));
}

const OverlayHudRootMenuItem* OverlayHudRootMenuItemAt(int subpage, int digit) {
	return subpage == 0 && digit >= 1 && digit <= OverlayHudRootMenuItemCount()
		? &kOverlayHudRootMenuItems[digit - 1] : nullptr;
}

const OverlayHudRootMenuItem* OverlayHudRootMenuItemForPage(int page) {
	for (const auto& item : kOverlayHudRootMenuItems)
		if (item.targetPage == page) return &item;
	return nullptr;
}

bool OverlayHudEditPage(int page) {
	return OverlayHudRootMenuItemForPage(page) != nullptr;
}

int OverlayHudEditMenuItemCountForPage(int page) {
	const auto* item = OverlayHudRootMenuItemForPage(page);
	return item ? item->editCount : 0;
}

const OverlayHudEditMenuItem* OverlayHudEditMenuItemAt(const OverlayHudRootMenuItem& page, int digit) {
	return digit >= 1 && digit <= page.editCount ? &page.editItems[digit - 1] : nullptr;
}

bool OverlayHudHubMenuAdjust(int direction) {
	const auto* page = OverlayHudRootMenuItemForPage(g_menuPage);
	if (!page) return false;
	auto& placement = page->placement;
	const auto& range = placement.range;
	placement.size = ClampAdd(placement.size, direction * range.step, range.minimum, range.maximum);
	SaveSettings();
	return true;
}

bool OverlayHudHubMenuKey(int digit) {
	if (g_menuPage != kMenuPageOverlayHud && !OverlayHudEditPage(g_menuPage)) return false;
	if (digit == 0) {
		g_menuPage = OverlayHudEditPage(g_menuPage) ? kMenuPageOverlayHud : kMenuPageCustomHudHub;
		g_menuSub = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (g_menuPage == kMenuPageOverlayHud) {
		const OverlayHudRootMenuItem* item = OverlayHudRootMenuItemAt(g_menuSub, digit);
		if (!item) return false;
		g_menuPage = item->targetPage;
		g_menuSub = 0;
	} else {
		const auto* editPage = OverlayHudRootMenuItemForPage(g_menuPage);
		if (!editPage) return false;
		const OverlayHudEditMenuItem* item = OverlayHudEditMenuItemAt(*editPage, digit);
		if (!item) return false;
		const bool ammo = g_menuPage == kMenuPageOverlayAmmo;
		const bool reload = g_menuPage == kMenuPageOverlayReload;
		const auto& placement = editPage->placement;
		switch (item->action) {
		case OverlayHudEditAction::ToggleEnabled:
			placement.enabled = !placement.enabled;
			break;
		case OverlayHudEditAction::AdjustSize: {
			const auto& range = placement.range;
			placement.size = placement.size >= range.maximum ? range.minimum
				: ClampAdd(placement.size, range.step, range.minimum, range.maximum);
			break;
		}
		case OverlayHudEditAction::Reset:
			if (ammo) g_overlayHudSettings.ammo.ResetPlacement();
			else if (reload) g_overlayHudSettings.reload.ResetPlacement();
			else g_overlayHudSettings.fire.ResetPlacement();
			break;
		case OverlayHudEditAction::CycleColor:
			if (ammo) g_overlayHudSettings.ammo.cursorColor = (g_overlayHudSettings.ammo.cursorColor + 1) % kOverlayHudColorCount;
			else g_overlayHudSettings.reload.color = (g_overlayHudSettings.reload.color + 1) % kOverlayHudColorCount;
			break;
		case OverlayHudEditAction::ToggleReloadHideXhair:
			g_overlayHudSettings.reload.hideCrosshair = !g_overlayHudSettings.reload.hideCrosshair;
			if (!g_overlayHudSettings.reload.hideCrosshair) g_reloadOverlaySuppressXhair = false;
			break;
		case OverlayHudEditAction::ToggleAmmoText:
			g_overlayHudSettings.ammo.showText = !g_overlayHudSettings.ammo.showText;
			break;
		case OverlayHudEditAction::CycleAmmoSide:
			g_overlayHudSettings.ammo.side = (g_overlayHudSettings.ammo.side + 1) % kOverlayHudSideCount;
			g_overlayHudSettings.ammo.offsetX = g_overlayHudSettings.ammo.offsetY = 0;
			break;
		case OverlayHudEditAction::CycleFireSide:
			g_overlayHudSettings.fire.side = (g_overlayHudSettings.fire.side + 1) % kOverlayHudSideCount;
			break;
		case OverlayHudEditAction::ToggleFireReload:
			g_overlayHudSettings.fire.showReload = !g_overlayHudSettings.fire.showReload;
			break;
		case OverlayHudEditAction::ToggleFireRecovery:
			g_overlayHudSettings.fire.showFire = !g_overlayHudSettings.fire.showFire;
			break;
		default:
			return false;
		}
		SaveSettings();
	}
	EngClientCmd("play buttons/button14");
	return true;
}
