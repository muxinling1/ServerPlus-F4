#include "menu/shell/skeeto_menu_shell_pages.h"
#include "platform/skeeto_career.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "platform/skeeto_workshop.h"

extern void MenuShellInvalidateFont();
extern void MenuShellApplyLayeredAlpha();
extern void MenuShellLanguagePublish();
extern bool g_needDefaultMenuBind;
extern int g_soundVolumeMenuSel;
extern int g_soundVolumeAuxSel;

bool MenuShellRootKey(int digit) {
	if (g_menuPage != kMenuPageRoot) return false;
	if (digit == 0) {
		if (g_menuSub > 0) {
			g_menuSub = 0;
			EngClientCmd("play buttons/button11");
			return true;
		}
		MenuToggle();
		return true;
	}
	const MenuRootItem* item = MenuRootItemAt(g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case MenuRootAction::OpenSearch:
		if (MenuShellDiscoveryRequest(true)) EngClientCmd("play buttons/button14"); return true;
	case MenuRootAction::OpenPage:
		g_menuPage = item->targetPage;
		if (item->resetSubpage) g_menuSub = 0;
		break;
	case MenuRootAction::OpenSoundMixer:
		g_menuPage = item->targetPage;
		g_menuSub = 0;
		g_soundVolumeMenuSel = 0;
		g_soundVolumeAuxSel = -1;
		break;
	case MenuRootAction::OpenCareerArchive:
		g_menuPage = item->targetPage;
		CareerArchiveRefresh();
		break;
	case MenuRootAction::OpenChangelog:
		SkeetoOpenRootDoc(u8"Skeeto_更新日志.txt",
			UiText(UiId::Text_57decb82, L"找不到 Skeeto 更新日志。\n请重新运行安装程序，或将 Skeeto_更新日志.txt 放到游戏根目录。"));
		break;
	}
	EngClientCmd("play buttons/button14");
	return true;
	return true;
}

bool MenuShellStyleKey(int digit) {
	if (g_menuPage != kMenuPageMenuStyle) return false;
	if (digit == 0) {
		g_menuPage = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const MenuStyleItem* item = MenuStyleItemAt(g_menuSub, digit);
	if (!item) return false;
	if (g_menuSub == 1) {
		if (item->action == MenuStyleAction::ToggleForceBind) {
			g_optForceMenuBind = !g_optForceMenuBind;
			if (g_optForceMenuBind) {
				g_needDefaultMenuBind = true;
				g_menuDefaultBindDone = false;
			} else {
				g_needDefaultMenuBind = false;
				g_menuDefaultBindDone = true;
			}
			SaveSettings();
			Log("menu: forceMenuBind=%d", g_optForceMenuBind ? 1 : 0);
			EngClientCmd("play buttons/button14");
			return true;
		}
		if (item->action == MenuStyleAction::ToggleOutline) {
			g_uiOutline = g_uiOutline ? 0 : 1;
			MenuShellInvalidateFont();
			SaveSettings();
			Log("menu: uiOutline=%d", g_uiOutline);
			EngClientCmd("play buttons/button14");
			return true;
		}
		if (item->action == MenuStyleAction::ToggleKbListSection) {
			g_optKbListSection = !g_optKbListSection;
			SaveSettings();
			Log("menu: kbListSection=%d", g_optKbListSection ? 1 : 0);
			EngClientCmd("play buttons/button14");
			return true;
		}
		return true;
	}
	return MenuSelectChoice(digit);
}

bool MenuShellStyleAdjust(int dir) {
	if (g_menuPage != kMenuPageMenuStyle) return false;
	if (g_menuSub != 0) return true;
	const auto* item = MenuStyleItemAt(g_menuSub, MenuChoiceDigit());
	if (!item) return true;
	switch (item->action) {
	case MenuStyleAction::SetLanguage:
		g_uiLang = MenuCycleWrap(g_uiLang, 0, 2, dir);
		MenuShellLanguagePublish();
		break;
	case MenuStyleAction::CycleSize:
		g_uiSizePct = ClampAdd(g_uiSizePct, dir * 10, 50, 100);
		break;
	case MenuStyleAction::CycleAlignX:
		g_uiAlignX = MenuCycleWrap(g_uiAlignX, 0, 2, dir);
		break;
	case MenuStyleAction::CycleAlignY:
		g_uiAlignY = MenuCycleWrap(g_uiAlignY, 0, 2, dir);
		break;
	case MenuStyleAction::CycleBackgroundAlpha:
		g_uiBgAlpha = ClampAdd(g_uiBgAlpha, dir * 10, 30, 100);
		break;
	case MenuStyleAction::CycleBackground:
		g_uiBg = MenuCycleWrap(g_uiBg, 0, kUiBgCount - 1, dir);
		break;
	case MenuStyleAction::CycleTextColor:
		g_uiText = MenuCycleWrap(g_uiText, 0, kUiTextCount - 1, dir);
		break;
	case MenuStyleAction::CycleTitleColor:
		g_uiTitle = MenuCycleWrap(g_uiTitle, 0, kUiTitleCount - 1, dir);
		break;
	case MenuStyleAction::CycleFont:
		g_uiFont = ClampAdd(g_uiFont, dir * 2, 14, 28);
		MenuShellInvalidateFont();
		break;
	default:
		return true;
	}
	MenuShellClampStyle();
	if (item->action == MenuStyleAction::CycleBackgroundAlpha) MenuShellApplyLayeredAlpha();
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}

int MenuShellRootSubForTargetPage(int targetPage) {
	for (int i = 0; i < MenuRootItemCount(); ++i) {
		if (kMenuRootItems[i].targetPage == targetPage)
			return i / kMenuRootItemsPerPage;
	}
	return -1;
}
