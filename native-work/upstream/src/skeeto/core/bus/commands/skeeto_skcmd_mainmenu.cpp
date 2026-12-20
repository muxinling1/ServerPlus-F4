#include "bus/commands/skeeto_skcmd_decls.h"
#include "bus/commands/skeeto_skcmd_mainmenu_bus_externs.h"
#include <Windows.h>
#include <cstdlib>
#include <cstdio>
#include <cstring>

int CmdArgC(const int* cmd);
const char* CmdArg(const int* cmd, int i);
void ConEcho(const char* s);

void SkCmd_MainMenuUi(int* cmd) {
	const char* arg = CmdArg(cmd,1);
	if (arg && !_stricmp(arg,"status")) {
		char line[384]{};
		snprintf(line,sizeof(line),"mainmenu: enabled=%d context=%d homepage=%u owned=%d native=%d modal=%d fault=%d popup=%s",
			g_optMainMenuUi ? 1 : 0,g_mainUiMenuContext.load() ? 1 : 0,g_mainUiHome,g_mainUiOwned ? 1 : 0,
			g_mainUiNative ? 1 : 0,g_mainUiModal ? 1 : 0,g_mainUiFault ? 1 : 0,g_mainUiModalName);
		ConEcho(line);
		snprintf(line,sizeof(line),"mainmenu: gate=%s last=%s paints=%u mode=%d connected=%d ingame=%d loading=%d root=%u visited=%d hits=%d popups=%d checked=%d",
			g_mainUiGate,g_mainUiLastGate,g_mainUiPaintCount,g_mainUiPaintMode,g_mainUiConnected?1:0,g_mainUiInGame?1:0,g_mainUiLoading?1:0,
			g_mainUiSearchRoot,g_mainUiSearchVisited,g_mainUiSearchHits,g_mainUiPopupTotal,g_mainUiPopupChecked);
		ConEcho(line);
		snprintf(line,sizeof(line),"mainmenu: popupclass=%s keyboard=%d mouse=%d children=%d bg-enabled=%d bg-active=%d hides=%u draws=%u",
			g_mainUiModalClass,g_mainUiModalKeyboard?1:0,g_mainUiModalMouse?1:0,g_mainUiModalChildren,
			g_optBackgroundEngine?1:0,g_backgroundWasMenuActive?1:0,g_mainUiHideCount,g_mainUiDrawCount);
		ConEcho(line);
		snprintf(line,sizeof(line),"mainmenu: panel=%d flyout=%d native-command=%s notice=%d underlay=%d layer-hook=%d backdrop=%d",g_mainUiPanel,g_mainUiFlyout,g_mainUiLastCommand,g_mainUiNotice,g_mainUiUnderlay.load(std::memory_order_relaxed)?1:0,g_backgroundGameUiHooked?1:0,g_mainUiBackdrop);
		ConEcho(line);
		snprintf(line,sizeof(line),"mainmenu: addon-load=%s (native GameUI completion state; sampled only beside a visible Addons button)",g_mainUiAddonsState<0?"unknown":g_mainUiAddonsState?"loading":"complete");
		ConEcho(line); return;
	}
	if(arg && !_stricmp(arg,"edit")){MainUiSetEnabled(true);g_mainUiRequest.store(3,std::memory_order_release);ConEcho("Close console to edit the homepage.");return;}
	if (arg && !_stricmp(arg,"native")) { MainUiUseNative(); return; }
	if (arg && (!_stricmp(arg,"1") || !_stricmp(arg,"home"))) MainUiSetEnabled(true);
	else if (arg && !_stricmp(arg,"0")) MainUiSetEnabled(false);
	else if (CmdArgC(cmd)<=1) MainUiSetEnabled(!g_optMainMenuUi);
	else { ConEcho("Usage: skeeto_mainmenu [0|1|home|native|edit|status]"); return; }
	ConEcho(g_optMainMenuUi ? "Skeeto homepage enabled. Close console to show it. Shortcuts: Homepage settings." : "Skeeto homepage disabled; stock UI restored on next Paint.");
}

void SkCmd_MainMenuNative(int*){MainUiShortcutRequest(0);}
void SkCmd_MainMenuHome(int*){MainUiShortcutRequest(1);}
void SkCmd_MainMenuEdit(int*){MainUiShortcutRequest(2);}
void SkCmd_MainMenuBgRgb(int* cmd){
 if(CmdArgC(cmd)==2&&!_stricmp(CmdArg(cmd,1),"reset")){g_mainUiBackdropRgb=0;MainUiSettingsChanged();return;}
 int rgb[3]{};bool ok=CmdArgC(cmd)==4;
 for(int i=0;i<3&&ok;++i){const char* arg=CmdArg(cmd,i+1);char* end=nullptr;long v=strtol(arg,&end,10);if(end==arg||*end||v<0||v>255)ok=false;else rgb[i]=(int)v;}
 if(!ok){ConEcho("Usage: skeeto_mainmenu_bg_rgb R G B (0-255) | reset");return;}
 g_mainUiBackdropRgb=(int)RGB(rgb[0],rgb[1],rgb[2]);MainUiSettingsChanged();
}
void SkCmd_MainMenuBackground(int* cmd){
 const char* arg=CmdArg(cmd,1);if(CmdArgC(cmd)>1&&strcmp(arg,"0")&&strcmp(arg,"1")){ConEcho("Usage: skeeto_mainmenu_background [0|1]; Esc restores menus");return;}
 if(CmdArgC(cmd)>1&&!strcmp(arg,"0")){g_mainUiBackgroundOnly.store(false,std::memory_order_relaxed);g_mainUiRequest.store(1,std::memory_order_release);return;}
 g_mainUiBackgroundOnly.store(true,std::memory_order_relaxed);g_mainUiRequest.store(4,std::memory_order_release);
 ConEcho("Background view requested. Close console; Esc restores menus.");
}