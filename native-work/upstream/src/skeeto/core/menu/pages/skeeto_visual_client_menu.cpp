#include "menu/pages/skeeto_visual_client_menu.h"
#include "bus/skeeto_proxy_bridge.h"

bool VisualClientMenuKey(int digit) {
	if (g_menuPage == kMenuPageColorCorrection) {
		if (digit == 0) {
			g_menuPage = kMenuPageForceCvar;
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const ColorCorrectionMenuItem* item = SinglePageMenuItemAt(kColorCorrectionMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case ColorCorrectionMenuAction::ToggleAll:
			g_optClientDisableColorCorrection = !g_optClientDisableColorCorrection;
			break;
		case ColorCorrectionMenuAction::ToggleEntities:
			g_optClientDisableColorCorrectionEntities = !g_optClientDisableColorCorrectionEntities;
			break;
		default:
			return true;
		}
		ClientUxApplyForceCvars(true);
		SaveSettings();
		Log("menu: colorCorrection all=%d entities=%d",
			g_optClientDisableColorCorrection ? 1 : 0,
			g_optClientDisableColorCorrectionEntities ? 1 : 0);
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageSpotlightVision) {
		if (digit == 0) {
			g_menuPage = 9;
			EngClientCmd("play buttons/button11");
			return true;
		}
		const SpotlightVisionMenuItem* item = SinglePageMenuItemAt(kSpotlightVisionMenuItems, g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case SpotlightVisionMenuAction::Toggle:
			SpotlightVisionSetEnabled(!g_optSpotlightVision, true);
			break;
		case SpotlightVisionMenuAction::SelectBrightness:
			g_spotlightMenuSel = 0;
			break;
		case SpotlightVisionMenuAction::SelectRadius:
			g_spotlightMenuSel = 1;
			break;
		case SpotlightVisionMenuAction::SelectColorR:
			g_spotlightMenuSel = 2;
			break;
		case SpotlightVisionMenuAction::SelectColorG:
			g_spotlightMenuSel = 3;
			break;
		case SpotlightVisionMenuAction::SelectColorB:
			g_spotlightMenuSel = 4;
			break;
		case SpotlightVisionMenuAction::PresetNatural:
			SpotlightVisionSetPreset(0);
			break;
		case SpotlightVisionMenuAction::PresetWarm:
			SpotlightVisionSetPreset(1);
			break;
		case SpotlightVisionMenuAction::PresetCool:
			SpotlightVisionSetPreset(2);
			break;
		default:
			return true;
		}
		EngClientCmd("play buttons/button14");
		return true;
	}
	return false;
}