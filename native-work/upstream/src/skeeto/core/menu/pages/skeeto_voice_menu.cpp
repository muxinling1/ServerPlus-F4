#include "menu/pages/skeeto_voice_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"
#include "menu/shell/skeeto_menu_page.h"
#include "shared/skeeto_runtime.h"
#include "hud/satellite/skeeto_voice_hud.h"
#include "hud/satellite/skeeto_voice_hud_externs.h"

int VoiceHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kVoiceHudMenuItems));
}

int BwSelfHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kBwSelfHudMenuItems));
}

static bool VoiceHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageVoiceHud) return false;
		if (digit == 0) { g_menuPage = 11; EngClientCmd("play buttons/button11"); return true; }
		const VoiceHudMenuItem* item = SinglePageMenuItemAt(kVoiceHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case VoiceHudMenuAction::Toggle:
			g_optVoiceHud = !g_optVoiceHud;
			if (!g_optVoiceHud) VoiceHudClear();
			break;
		case VoiceHudMenuAction::AdjustScale:
			g_voiceHudScale = MenuCycleStep(g_voiceHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			g_voiceHudScale = HudClampScale(g_voiceHudScale);
			break;
		case VoiceHudMenuAction::ResetPosition:
			g_voiceHudAbs = false;
			g_voiceHudAlign = 4;
			g_voiceHudOffX = 0;
			g_voiceHudOffY = 0;
			break;
		default:
			return true;
		}
		ClampVoiceHud();
		SaveSettings();
		Log("menu: voiceHud=%d ox=%d oy=%d font=%d scale=%d",
			g_optVoiceHud ? 1 : 0, g_voiceHudOffX, g_voiceHudOffY,
			g_voiceHudFont, g_voiceHudScale);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

static bool BwSelfHudMenuKeyImpl(int digit) {
	if (g_menuPage != kMenuPageBwSelfHud) return false;
		if (digit == 0) { g_menuPage = 11; EngClientCmd("play buttons/button11"); return true; }
		const BwSelfHudMenuItem* item = SinglePageMenuItemAt(kBwSelfHudMenuItems, g_menuSub, digit);
		if (!item) return false;
		switch (item->action) {
		case BwSelfHudMenuAction::Toggle:
			g_optBwSelfHud = !g_optBwSelfHud;
			break;
		case BwSelfHudMenuAction::AdjustScale:
			g_bwSelfHudScale = MenuCycleStep(g_bwSelfHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			g_bwSelfHudScale = HudClampScale(g_bwSelfHudScale);
			break;
		case BwSelfHudMenuAction::ToggleStyle:
			g_worldNoticeTextureStyles ^= WorldNoticeBadgeBit(WorldNoticeBadge::SelfBlackWhite);
			break;
		case BwSelfHudMenuAction::ResetPosition:
			BwSelfHudResetPos();
			break;
		default:
			return true;
		}
		ClampBwSelfHud();
		SaveSettings();
		Log("menu: bwSelfHud=%d ox=%d oy=%d scale=%d",
			g_optBwSelfHud ? 1 : 0, g_bwSelfHudOffX, g_bwSelfHudOffY,
			g_bwSelfHudScale);
		EngClientCmd("play buttons/button14");
		return true;
	
	return false;
}

bool VoiceHudMenuKey(int digit) {
	if (VoiceHudMenuKeyImpl(digit)) return true;
	if (BwSelfHudMenuKeyImpl(digit)) return true;
	return false;
}

static void MenuBumpHudScaleLocal(int* scale, int delta) {
	if (!scale) return;
	*scale = ClampAdd(*scale, delta, kHudScaleMin, kHudScaleMax);
	*scale = HudClampScale(*scale);
	SaveSettings();
}

static bool VoiceHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageVoiceHud) return false;

		if (MenuFontAdjustHeld()) {
			g_voiceHudFont = ClampAdd(g_voiceHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
			g_voiceHudLayoutFont = g_voiceHudFont;
			VoiceHudInvalidateFont();
			ClampVoiceHud();
			SaveSettings();
		} else MenuBumpHudScaleLocal(&g_voiceHudScale, dir * kHudScaleStep);
		return true;
}

static bool BwSelfHudMenuAdjustImpl(int dir) {
	if (g_menuPage != kMenuPageBwSelfHud) return false;
	MenuBumpHudScaleLocal(&g_bwSelfHudScale, dir * kHudScaleStep);
	return true;
}

bool VoiceHudMenuAdjust(int dir) {
	if (VoiceHudMenuAdjustImpl(dir)) return true;
	if (BwSelfHudMenuAdjustImpl(dir)) return true;
	return false;
}

