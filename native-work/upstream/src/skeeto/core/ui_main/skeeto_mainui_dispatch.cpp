#include "ui_main/skeeto_mainui_dispatch.h"
#include "settings/skeeto_settings_save_schedule.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "ui_main/skeeto_mainui_paint_state.h"
#include "ui_main/skeeto_mainui_shell_state.h"
#include "bus/skeeto_proxy_bridge.h"
#include "chapstats/skeeto_chapstats_score_config.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include "clientux/system/skeeto_catalog_precache_externs.h"
#include "platform/skeeto_vgui_panel.h"
#include "ui_main/skeeto_mainui_widgets_pump.h"
#include "clientux/system/skeeto_catalog_precache.h"
#include "clientux/system/skeeto_cfg_override_externs.h"
#include "clientux/system/skeeto_game_events_shared.h"
#include "clientux/system/skeeto_skt_cvar.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "platform/skeeto_background.h"
#include "platform/skeeto_background_externs.h"
#include "platform/skeeto_career.h"
#include "settings/skeeto_chapstats_settings.h"
#include "settings/skeeto_clientux_settings.h"
#include "settings/skeeto_navigation_settings.h"
#include "settings/skeeto_settings_registry.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include "ui_main/skeeto_mainui_config.h"
#include "ui_main/skeeto_mainui_editor.h"
#include "ui_main/skeeto_mainui_editor_host.h"
#include "ui_main/skeeto_mainui_home_view.h"
#include "ui_main/skeeto_mainui_hub.h"
#include "ui_main/skeeto_mainui_layout.h"
#include "ui_main/skeeto_mainui_paint.h"
#include "ui_main/skeeto_mainui_services.h"
#include "ui_main/skeeto_mainui_shortcuts.h"
#include "ui_main/skeeto_mainui_sliders.h"
#include "ui_main/skeeto_mainui_home_paint.h"
#include "menu/pages/skeeto_sound_volume_menu.h"
#include "menu/shell/skeeto_menu_page.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "clientux/system/skeeto_sound_volume_defs.h"
#include "clientux/system/skeeto_sound_volume_runtime.h"
#include "bus/skeeto_proxy_bridge.h"
#include "clientux/music/skeeto_last_music.h"
#include "clientux/music/skeeto_safe_music.h"

#include <cmath>
#include <float.h>
#include <cstring>
#include <cwchar>

static int g_mainUiFriendVisibleRows = 0;

// MainUi — opt-in disconnected homepage, on the existing game/Paint thread.
// No new hook/window/worker. Discovery is capped and throttled; input is an
// explicit user-edge path, like MenuPollPaintKeys, never a repeating action.
unsigned int g_mainUiHome = 0;
unsigned int g_mainUiParent = 0;
uint32_t g_mainUiIdentity = 0;
bool g_mainUiOwned = false;
bool g_mainUiDraw = false;
bool g_mainUiNative = false;
bool g_mainUiFault = false;
bool g_mainUiModal = false;
DWORD g_mainUiSearchAt = 0;
DWORD g_mainUiPopupAt = 0;
char g_mainUiModalName[64]{};
char g_mainUiModalClass[64]{};
bool g_mainUiModalKeyboard = false;
bool g_mainUiModalMouse = false;
int g_mainUiModalChildren = 0;
int g_mainUiPopupTotal = 0;
int g_mainUiPopupChecked = 0;
const char* g_mainUiGate = "not-painted";
const char* g_mainUiLastGate = "not-painted";
unsigned g_mainUiPaintCount = 0;
unsigned g_mainUiHideCount = 0;
unsigned g_mainUiDrawCount = 0;
int g_mainUiPaintMode = 0;
int g_mainUiSearchVisited = 0;
int g_mainUiSearchHits = 0;
bool g_mainUiConnected = false;
bool g_mainUiInGame = false;
bool g_mainUiLoading = false;
unsigned int g_mainUiSearchRoot = 0;
std::atomic_int g_mainUiRequest{0}; // 1 resume, 2 original; applied only by Paint.
unsigned long g_mainUiFonts[4]{};
int g_mainUiFontPx[4]{};
int g_mainUiFontEpoch = 0;
int g_mainUiSw = 0;
int g_mainUiSh = 0;
int g_mainUiFocus = 0;
int g_mainUiPressed = -1;
bool g_mainUiInputSeed = true;
static bool g_mainUiKeys[9]{};
int g_mainUiPanel = 0;
int g_mainUiFlyout = -1;
static int g_mainUiFlyAnchor=100;
int g_mainUiVolumePage=0;
int g_mainUiNotice=0;
DWORD g_mainUiCareerReadAt=0;
DWORD g_mainUiBgReadAt=0;
wchar_t g_mainUiBgName[112]{};
unsigned g_mainUiTextRevision = 0;
char g_mainUiLastCommand[64]{};
static bool g_mainUiResolving=false;
static int g_mainUiCustomMenu = -1;
int g_mainUiCustomPage = 0;
void MainUiDispatch(int action);
static bool MainUiFriendHitAllowed(int);
static void MainUiFriendsNext(int);
static void MainUiPollInput();
bool g_mainUiMouseMode = true;
static int g_mainUiMouseX = -1, g_mainUiMouseY = -1;
bool g_mainUiHotkeySeed = true;
bool g_mainUiF8 = false;
bool g_mainUiF9 = false;
void MainUiSettingsChanged();
COLORREF MainUiSlotColor(int);
// Fixed F3/F4/F5 defaults never mutate engine binds; optional custom binds remain available.
bool g_mainUiShowHints = true;
bool g_mainUiShowVersion = true;
bool g_mainUiShowGameName = true;
bool g_mainUiShowLogo = true;
bool g_mainUiShowAccentLine = true;
bool g_mainUiTextAutoScale = true;
static DWORD g_mainUiShortcutStamp=0;
bool g_mainUiEditorKeyDown=false;
int g_mainUiSettingsPage=0;
int g_mainUiCareerPage=0;
bool g_mainUiEditorRequested=false;
void MainUiShortcutRequest(int which){
 if(!g_engine||!SkeetoFeaturesOn()||EngConnected()||EngInGame()||EngDrawingLoading()||g_mainUiShortcuts.capture>=0||MainUiEditorTextActive())return;
 DWORD now=GetTickCount();if(g_mainUiShortcutStamp&&(DWORD)(now-g_mainUiShortcutStamp)<80u)return;g_mainUiShortcutStamp=now;
 if(which==0)g_mainUiRequest.store(2,std::memory_order_release);
 else {if(!g_optMainMenuUi)MainUiSetEnabled(true);g_mainUiRequest.store(which==2?(MainUiEditorActive()?5:3):1,std::memory_order_release);}
}
static void MainUiShortcutsPump(){
 if(!g_ready.load(std::memory_order_relaxed))return;
 if(MainUiRefreshBindings()){g_mainUiHotkeySeed=true;g_mainUiInputSeed=true;++g_mainUiTextRevision;}
}
void MainUiShortcutsPumpBridge() { MainUiShortcutsPump(); }
void MainUiSound(bool select){static DWORD last=0;DWORD now=GetTickCount();if(!select && last && (DWORD)(now-last)<80u)return;last=now;EngClientCmd(select?"play UI/menu_accept.wav":"play UI/menu_focus.wav");}

MainUiButton g_mainUiButtons[kMainUiHitMax]{};
int g_mainUiButtonCount = 0;

void MainUiSettingsChanged() { MainUiConfigMarkDirty(GetTickCount() + 400u); }
static void MainUiSharedSettingsChanged(){RequestDeferredSettingsSave(GetTickCount()+400u);}
void MainUiSetEnabled(bool enabled) {
	g_optMainMenuUi = enabled;
	g_mainUiRequest.store(enabled ? 1 : 2, std::memory_order_release);
	MainUiSettingsChanged();
}
void MainUiUseNative() {
	g_mainUiRequest.store(2, std::memory_order_release);
}
static void MainUiAddonsStop(){g_mainUiAddonsState=-1;g_mainUiAddonsReadAt=0;}
void MainUiRestore() {
 MainUiFriendsStop();
 MainUiAddonsStop();
	if (!g_mainUiQuitting && g_mainUiOwned && MainUiHomeMatches()) {
		if (!HudVguiIsVisible(g_mainUiHome) && !g_hvPanelFaulted)
			HudVguiSetVisible(g_mainUiHome, true);
	}
	g_mainUiOwned = false;
	g_mainUiDraw = false;g_mainUiShortcuts.capture=-1;
	g_mainUiUnderlay.store(false, std::memory_order_release);
	g_mainUiInputReady.store(false, std::memory_order_release);
	if (g_menuVisible && g_mainUiMenuContext.load(std::memory_order_relaxed)
		&& !MainUiMenuDiscoveryOwnsFocus(GetForegroundWindow()))
		g_menuParked = true;
	g_mainUiInputSeed = true;
	g_mainUiPressed = -1;
	MainUiEditorSuspendInput();
}
static void MainUiOpenSettings(int page) {
	if (!g_menuVisible) MenuToggle();
	if (!g_menuVisible) return;
	g_menuPage = page; g_menuSub = 0; g_menuPagePrev = -1;
	MenuMarkDirty();
	g_mainUiInputSeed = true;
}
struct MainUiMode { const char* id; UiTextEntry title; bool solo; const char* team; };
bool MainUiOpenNative(const char* command) {
	// Click/Enter edge on Paint thread, never a per-frame command or a worker call.
	// VGUI_Panel009::GetPanel(55) checks the module and returns the primary Panel.
	// Retail MainMenu::OnCommand is primary-vtable slot 96 (thiscall, ret 4).
	using GetPanelFn = void*(__thiscall*)(void*,unsigned int,const char*);
	using CommandFn = void(__thiscall*)(void*,const char*);
	static HMODULE checkedModule = nullptr;
	static uintptr_t expectedCommand = 0;
	HMODULE module = GetModuleHandleA("gameui.dll");
	if (!module || !command || !command[0] || !MainUiHomeMatches()) { g_mainUiNotice=1; return false; }
	if (module != checkedModule) {
		checkedModule=module;
		// Unique retail command dispatcher, verified against the current x86 DLL.
		expectedCommand=FindPat("gameui.dll", "55 8B EC 81 EC CC 01 00 00 A1 ? ? ? ? 33 C5 89 45 FC 53 8B 5D 08 56 57 8B F1 89 9D 68 FE FF FF");
	}
	auto getPanel=(GetPanelFn)VGet(g_ipanel,55);
	if (!expectedCommand || !getPanel || !IsExec((void*)getPanel)) { g_mainUiNotice=1; return false; }
	__try {
		void* panel=getPanel(g_ipanel,g_mainUiHome,"GameUI");
		auto onCommand=panel ? (CommandFn)VGet(panel,96) : nullptr;
		if (!onCommand || (uintptr_t)onCommand!=expectedCommand || !IsExec((void*)onCommand)) {
			g_mainUiNotice=1; return false;
		}
		// Restore the parent for native dialog close/focus handling. This is a
		// temporary handoff, not F8/native mode: the custom home resumes itself.
		MainUiRestore();
		g_mainUiNative=false; g_mainUiFlyout=-1;
		strncpy_s(g_mainUiLastCommand,command,_TRUNCATE);
		onCommand(panel,command);
		// This action opens Steam's binding overlay rather than a VGUI dialog.
		// Its active state is not exposed by our current input gate.
		if (!_stricmp(command,"SteamController")) g_mainUiNative=true;
		g_mainUiPopupAt=0; g_mainUiInputSeed=true; g_mainUiNotice=0;
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_mainUiFault=true; g_mainUiNotice=1; MainUiGate("native-command-fault"); MainUiRestore(); return false;
	}
}

// One explicit click on Paint; names narrow the search, exact dispatcher
// identity is required before calling the retail FoundGames Panel slot 96.
static void MainUiFindLobbySource(unsigned int p,int depth,int* budget,unsigned int* found,int* hits){
 if(!p||*budget<=0||depth>6||g_hvPanelFaulted)return;--*budget;
 if(!HudVguiIsVisible(p)||g_hvPanelFaulted)return;
 const char* name=HudVguiName(p);
 if(!_stricmp(name,"FoundGames")){*found=p;++*hits;return;}
 if(!_stricmp(name,"MainMenu"))return;
 int n=HudVguiChildCount(p);if(n<0||n>256){*budget=0;return;}
 for(int i=0;i<n&&*budget>0&&!g_hvPanelFaulted;++i)MainUiFindLobbySource(HudVguiChild(p,i),depth+1,budget,found,hits);
}
static bool MainUiOpenLobby(const char* mode="coop"){
 static HMODULE checked=nullptr;static uintptr_t expected=0;
 HMODULE module=GetModuleHandleA("gameui.dll");
 if(!module){g_mainUiNotice=1;return false;}
 if(module!=checked){checked=module;expected=FindPat("gameui.dll","55 8B EC 83 EC 4C A1 ? ? ? ? 33 C5 89 45 FC 53 8B 5D 08 56 57 68 ? ? ? ? 53 8B F1 E8 ? ? ? ? 83 C4 08 85 C0");}
 if(!expected){g_mainUiNotice=1;return false;}
 char open[80]{};snprintf(open,sizeof(open),"FriendsMatch_%s",mode);
 if(!MainUiOpenNative(open))return false;
 int budget=192,hits=0;unsigned int found=0;
 MainUiFindLobbySource(HudVguiEnginePanel(1),0,&budget,&found,&hits);
 if(!found||hits!=1||!budget||g_hvPanelFaulted){g_mainUiNotice=1;return false;}
 using GetPanelFn=void*(__thiscall*)(void*,unsigned int,const char*);
 using CommandFn=void(__thiscall*)(void*,const char*);
 auto getPanel=(GetPanelFn)VGet(g_ipanel,55);
 if(!getPanel||!IsExec((void*)getPanel)){g_mainUiNotice=1;return false;}
 __try{void* panel=getPanel(g_ipanel,found,"GameUI");auto command=panel?(CommandFn)VGet(panel,96):nullptr;
  if(!command||(uintptr_t)command!=expected||!IsExec((void*)command)){g_mainUiNotice=1;return false;}
  command(panel,"CreateGame");snprintf(g_mainUiLastCommand,sizeof(g_mainUiLastCommand),"FriendsMatch_%s / CreateGame",mode);g_mainUiPopupAt=0;g_mainUiInputSeed=true;return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){g_mainUiFault=true;g_mainUiNotice=1;MainUiRestore();return false;}
}

#include "ui_main/skeeto_mainui_native.h"
#include "ui_main/skeeto_mainui_widgets.h"

static int CycleWrap(int v, int lo, int hi) { return MenuCycleWrap(v, lo, hi); }
// Match UI keeps its own difficulty dropdown; z_difficulty before Open is often
// overwritten when the player confirms. Reapply for a local listen-host start.
static int g_mainUiExpertPending = 0;
void MainUiPushExpertDifficulty() {
	EngClientCmdUnrestricted("z_difficulty Impossible");
	CvarWriteValue("z_difficulty", "Impossible");
	g_mainUiExpertPending = 2;
}
void MainUiClearExpertPending() {
	g_mainUiExpertPending = 0;
}
void MainUiConsumeExpertPending() {
	if (g_mainUiExpertPending <= 0) return;
	if (!ListenIsHost()) {
		g_mainUiExpertPending = 0;
		return;
	}
	EngClientCmdUnrestricted("z_difficulty Impossible");
	CvarWriteValue("z_difficulty", "Impossible");
	--g_mainUiExpertPending;
}
static std::atomic<int> g_mainUiQuickTestLoadoutState{ 0 };
static std::atomic<DWORD> g_mainUiQuickTestLoadoutArmedAt{ 0 };
static const char* MainUiQuickTestMapName(int id) {
	switch (id) {
	case 1: return "tumtara";
	case 2: return "tumtara_l4d1";
	case 3: return "range_whitaker";
	case 4: return "range_whitaker_l4d1";
	case 5: return "range";
	case 6: return "tgxl_day";
	case 7: return "tgxl_night";
	case 8: return "tankskeeting";
	case 9: return "0resort_sea_sunset";
	case 10: return "0resort_sea_night";
	case 11: return "0resort_sea_day";
	case 12: return "0resort_beach_day";
	case 13: return "0resort_beach_night";
	case 14: return "0resort_beach_sunset";
	case 15: return "df_shootingarea";
	case 16: return "df_shootingarea_l4d1";
	default: return nullptr;
	}
}
static void MainUiQuickTestLoadoutArm(int mapId) {
	if (!MainUiQuickTestMapName(mapId)) return;
	g_mainUiQuickTestLoadoutArmedAt.store(GetTickCount(), std::memory_order_relaxed);
	g_mainUiQuickTestLoadoutState.store(mapId, std::memory_order_release);
}
void MainUiQuickTestLoadoutLevelInit(const char* mapName) {
	int state = g_mainUiQuickTestLoadoutState.load(std::memory_order_acquire);
	if (!state) return;
	const int mapId = state < 0 ? -state : state;
	const char* expected = MainUiQuickTestMapName(mapId);
	if (!ListenIsHost() || !mapName || !expected || _stricmp(mapName, expected) != 0) {
		g_mainUiQuickTestLoadoutState.compare_exchange_strong(state, 0, std::memory_order_acq_rel);
		return;
	}
	if (state > 0)
		g_mainUiQuickTestLoadoutState.compare_exchange_strong(state, -state, std::memory_order_acq_rel);
}
void MainUiQuickTestLoadoutPump() {
	int state = g_mainUiQuickTestLoadoutState.load(std::memory_order_acquire);
	if (!state) return;
	if ((DWORD)(GetTickCount() - g_mainUiQuickTestLoadoutArmedAt.load(std::memory_order_relaxed)) >= 300000u) {
		g_mainUiQuickTestLoadoutState.compare_exchange_strong(state, 0, std::memory_order_acq_rel);
		return;
	}
	if (state > 0) return; // Wait for LevelInit to confirm the selected test map.
	if (!ListenIsHost()) {
		g_mainUiQuickTestLoadoutState.compare_exchange_strong(state, 0, std::memory_order_acq_rel);
		return;
	}
	if (!g_paintInGame.load(std::memory_order_relaxed)
		|| g_dbgLifeState.load(std::memory_order_relaxed) != 0
		|| g_dbgLocalTeam.load(std::memory_order_relaxed) != 2
		|| g_dbgObsMode.load(std::memory_order_relaxed) != 0)
		return;
	if (!g_mainUiQuickTestLoadoutState.compare_exchange_strong(state, 0, std::memory_order_acq_rel))
		return;
	// The local test-map host gets one kit; laser attaches to the SMG.
	EngClientCmdUnrestricted("sv_cheats 1; give knife; give smg_silenced; slot1; upgrade_add LASER_SIGHT; give first_aid_kit; give pain_pills; give molotov");
}
static void MainUiPlayCurrentMutation(){
 // Retail PlayChallenge reads this archived ConVar. Copy on click only.
 char mode[48]{};bool valid=false;
 __try{const char* value=SktCvarReadCString(CvarFind("ui_mainmenu_challenge"));if(value){size_t n=strnlen_s(value,sizeof(mode));valid=n>0&&n<sizeof(mode);for(size_t i=0;i<n&&valid;++i)valid=(value[i]>='a'&&value[i]<='z')||(value[i]>='A'&&value[i]<='Z')||(value[i]>='0'&&value[i]<='9')||value[i]=='_';if(valid)memcpy(mode,value,n);}}
 __except(EXCEPTION_EXECUTE_HANDLER){valid=false;}
 if(!valid){MainUiOpenNative("ChooseChallengeMode");return;}
 char command[64]{};snprintf(command,sizeof(command),"SoloPlay_%s",mode);
	MainUiClearExpertPending();MainUiOpenNative(command);
}
struct MainUiNativeVolumeState {int percent=0,sent=-1;DWORD readAt=0,sendAt=0;bool available=false;};
static MainUiNativeVolumeState g_mainUiNativeVolumes[2]{};
static int* MainUiNativeVolumeValue(int action) {
 if(action<584||action>585)return nullptr;auto& state=g_mainUiNativeVolumes[action-584];DWORD now=GetTickCount();
 if(!state.readAt||(DWORD)(now-state.readAt)>=250u){state.readAt=now;float v=0;void* var=CvarFind(action==584?"volume":"snd_musicvolume");state.available=var&&CvarReadPair(var,nullptr,&v)&&_finite(v);if(state.available){if(v<0)v=0;if(v>1)v=1;state.percent=(int)(v*100.f+.5f);state.sent=state.percent;}}
 return state.available?&state.percent:nullptr;
}
static void MainUiNativeVolumeSet(int action,int percent,bool force=false) {
 if(!MainUiNativeVolumeValue(action))return;auto& state=g_mainUiNativeVolumes[action-584];if(percent<0)percent=0;if(percent>100)percent=100;state.percent=percent;DWORD now=GetTickCount();state.readAt=now;
 if(state.sent==percent||(!force&&state.sendAt&&(DWORD)(now-state.sendAt)<50u))return;
 char cmd[96]{};snprintf(cmd,sizeof(cmd),"%s %.2f",action==584?"volume":"snd_musicvolume",percent/100.0);EngClientCmd(cmd);state.sent=percent;state.sendAt=now;
}
int* MainUiSliderValue(int action) {
	if(action==584||action==585)return MainUiNativeVolumeValue(action);
	if (action==500) return &g_backgroundVolume;
	if (action>=501 && action<=516) return SoundVolumePercentPtr(action-501);
	if (action==517) return &g_optSfxVol;
	if (action==518) return SafeMusicVolumePtr();
	if (action==519) return &g_mainUiBackdrop;
	return nullptr;
}
static int MainUiSliderStep(int action) {
	if (action == 519) return 5; // panel backdrop opacity, not volume
	if (MainUiSliderValue(action)) return g_optClientSoundVolStep; // Main UI volumes default 1%
	return 5;
}
static void MainUiSetSlider(int action,int percent) {
 if(action==584||action==585){MainUiNativeVolumeSet(action,percent);return;}
	int* value=MainUiSliderValue(action);
	if (!value) return;
	if (percent<0) percent=0;
	if (percent>100) percent=100;
	if (*value==percent) return;
	*value=percent;
	if (action==500) {
		SkeetoBackgroundSetVolume(percent);
		BackgroundPushVolumeConVar(percent);
	} else if (action!=519) AudioMixerPushConVars();
	if(action==519)MainUiSettingsChanged();else MainUiSharedSettingsChanged();
}
static void MainUiDragSlider(int action,int x,bool final=false) {
	for (int i=0;i<g_mainUiButtonCount;++i) {
		const auto& b=g_mainUiButtons[i];
		if (b.action!=action || b.x1<=b.x0) continue;
		int percent=MulDiv(x-b.x0,100,b.x1-b.x0);
		const int step=MainUiSliderStep(action);
		if (step>0) percent=((percent+step/2)/step)*step;
		if(action==584||action==585)MainUiNativeVolumeSet(action,percent,final);else MainUiSetSlider(action,percent);
		return;
	}
}
void MainUiSelectPanel(int panel) {
	g_mainUiPanel=panel;g_mainUiShortcuts.capture=-1;g_mainUiFlyout=-1;
	g_mainUiPressed=-1; g_mainUiFocus=panel ? 13 : 100;
	if (panel==3) {
		// Same bounded Steam-stat refresh as the existing explicit menu action.
		// No periodic refresh or file work in the homepage's Paint loop.
		if (!g_mainUiCareerReadAt || (LONG)(GetTickCount()-g_mainUiCareerReadAt)>=2000) {
			CareerArchiveRefresh(); g_mainUiCareerReadAt=GetTickCount();
		}
	}
}
void MainUiDispatch(int action) {
	if (!g_mainUiDraw || !g_mainUiInputReady.load(std::memory_order_relaxed)) return;
	if(MainUiEditorActive()){MainUiEditorAction(action);return;}
 if(action>=10000&&action<50000&&MainUiFriendHitAllowed(action)){int row=(action-10000)%32;if(row==31){MainUiFriendsNext((action-10000)/32);g_mainUiPressed=-1;}else MainUiOpenNative("FriendsMatch_");return;}

	if(g_mainUiFlyout==12&&!g_mainUiResolving&&MainUiCustomDispatch(action))return;
	if(!g_mainUiResolving && MainUiLayoutDispatch(action))return;
	if(action==208){MainUiEditorBegin();return;}
	if(MainUiHubDispatch(action))return;
	if (action>=100 && action<108) {
		const int fly=action-100;
		g_mainUiFlyout=g_mainUiFlyout==fly ? -1 : fly;
		g_mainUiFlyAnchor=action; g_mainUiPressed=-1; g_mainUiFocus=g_mainUiFlyout<0 ? action : 300; return;
	}
	if (action>=300 && action<316) {
		MainUiFlyItem items[16]{};
		const int n=MainUiFlyoutItems(items),index=action-300;
		if (index>=n) return;
        if(g_mainUiFlyout==7&&index==1){MainUiPlayCurrentMutation();return;}
		if(g_mainUiFlyout==14){
			// Official quick entry: Expert + coop.
            char command[128]{};snprintf(command,sizeof(command),"z_difficulty Impossible; map %s coop",items[index].command);
            MainUiRestore();g_mainUiFlyout=-1;EngClientCmdUnrestricted(command);return;
        }
        if (items[index].console) {
			if (!items[index].command) {
				g_mainUiFlyout=g_mainUiFlyout==10 ? 11 : 10;
				g_mainUiPressed=-1; g_mainUiFocus=300; return;
			}
			if (items[index].quickLoadoutMapId)
				MainUiQuickTestLoadoutArm(items[index].quickLoadoutMapId);
			MainUiRestore(); g_mainUiFlyout=-1;
			EngClientCmdUnrestricted(items[index].command); return;
		}
		char command[64]{};
		snprintf(command,sizeof(command),"%s%s",items[index].command,items[index].mode ? items[index].mode : "");
		// Match entries push Expert. SoloPlay keeps the native difficulty selection.
		if (items[index].command && !_strnicmp(items[index].command, "SoloPlay", 8))
			MainUiClearExpertPending();
		else if (items[index].command && (!_strnicmp(items[index].command, "FriendsMatch", 12)
			|| !_strnicmp(items[index].command, "CustomMatch", 11)
			|| !_strnicmp(items[index].command, "QuickMatch", 10)))
			MainUiPushExpertDifficulty();
		MainUiOpenNative(command); return;
	}
	switch (action) {
	case 220:g_mainUiFlyout=g_mainUiFlyout==14?-1:14;g_mainUiFlyAnchor=action;g_mainUiPressed=-1;g_mainUiFocus=g_mainUiFlyout<0?action:300;break;
	case 0: MainUiOpenLobbyPreset("coop - - Impossible friends listen");break;
	case 1: MainUiOpenNative("OpenServerBrowser"); break;
	case 2: g_mainUiFlyout=-1; MainUiOpenSettings(0); break;
	case 3: MainUiSelectPanel(1); break;
	case 4: MainUiRestore(); g_mainUiNative=true; g_mainUiFlyout=-1; break;
	case 5:
        MainUiConfigRequestImmediateSave();
        g_mainUiQuitting=true;g_mainUiInputReady.store(false,std::memory_order_release);g_mainUiPressed=-1; EngClientCmdUnrestricted("quit"); break;
	case 8: MainUiSelectPanel(4); break;
	case 11: MainUiSelectPanel(2); break;
	case 12: MainUiSelectPanel(3); break;
	case 13: g_mainUiFlyout=-1;MainUiSelectPanel(0); break;
	case 14: EngClientCmdUnrestricted("skeeto_background_toggle"); break;
	case 15: EngClientCmdUnrestricted("skeeto_background_next"); break;
	case 16: g_backgroundFit=CycleWrap(g_backgroundFit,-1,SKEETO_BG_STRETCH); SkeetoBackgroundSetFit(g_backgroundFit); MainUiSharedSettingsChanged(); break;
	case 17:
		g_optBackgroundRandomStart=!g_optBackgroundRandomStart;
		if (g_backgroundCoreInitialized.load(std::memory_order_acquire)) SkeetoBackgroundSetRandomStart(g_optBackgroundRandomStart);
		MainUiSharedSettingsChanged(); break;
	case 18:
		g_optBackgroundMp4Advance=CycleWrap(g_optBackgroundMp4Advance,SKEETO_BG_MP4_LOOP,SKEETO_BG_MP4_RANDOM);
		if (g_backgroundCoreInitialized.load(std::memory_order_acquire))
			SkeetoBackgroundSetMp4Advance(g_optBackgroundMp4Advance);
		MainUiSharedSettingsChanged(); break;
	case 19: g_optClientSoundVolume=!g_optClientSoundVolume; AudioMixerPushConVars(); MainUiSharedSettingsChanged(); break;
	case 20: g_mainUiPressed=-1; g_mainUiVolumePage=(g_mainUiVolumePage+2)%3; break;
	case 21: g_mainUiPressed=-1; g_mainUiVolumePage=(g_mainUiVolumePage+1)%3; break;
	case 23: g_mainUiAccent=(g_mainUiAccent+1)%6; MainUiSettingsChanged(); break;
    case 588:g_mainUiShortcuts.fixed=!g_mainUiShortcuts.fixed;MainUiInvalidateBindings();g_mainUiHotkeySeed=true;MainUiSettingsChanged();break;
    case 586:g_mainUiBackdropFollow=!g_mainUiBackdropFollow;MainUiSettingsChanged();break;
    case 587:{int at=-1;for(int i=0;i<12;++i)if(g_mainUiBackdropRgb==(int)MainUiSlotColor(i))at=i;g_mainUiBackdropRgb=at==11?0:(int)MainUiSlotColor(at+1);MainUiSettingsChanged();break;}
	case 540:case 541:case 542:g_mainUiSettingsPage=action-540;g_mainUiShortcuts.capture=-1;break;
    case 530:g_mainUiShowHints=!g_mainUiShowHints;MainUiSettingsChanged();break;
    case 531:g_mainUiShowVersion=!g_mainUiShowVersion;MainUiSettingsChanged();break;
    case 532:g_mainUiShowGameName=!g_mainUiShowGameName;MainUiSettingsChanged();break;
    case 533:case 534:case 535:if(!g_mainUiShortcuts.fixed)MainUiStartKeyCapture(action-533, g_mainUiInputSeed, g_mainUiPressed);break;
    case 580:g_mainUiTextAutoScale=!g_mainUiTextAutoScale;MainUiSettingsChanged();break;
    case 581:g_mainUiShowLogo=!g_mainUiShowLogo;MainUiSettingsChanged();break;
    case 582:g_mainUiShowAccentLine=!g_mainUiShowAccentLine;MainUiSettingsChanged();break;
    case 583:g_mainUiAppliedLayout.hideDecor=!g_mainUiAppliedLayout.hideDecor;MainUiSettingsChanged();break;
    case 537:g_mainUiCareerPage=(g_mainUiCareerPage+4)%5;++g_mainUiTextRevision;break;
    case 538:g_mainUiCareerPage=(g_mainUiCareerPage+1)%5;++g_mainUiTextRevision;break;
    case 539:CareerArchiveRefresh();g_mainUiCareerReadAt=GetTickCount();++g_mainUiTextRevision;break;
    case 528: {const int next=g_mainUiButtonLimit==256?512:256;if(g_mainUiAppliedLayout.count<=next){g_mainUiButtonLimit=next;MainUiSettingsChanged();}break;}
	case 27: g_mainUiBackgroundOnly.store(true,std::memory_order_relaxed);g_mainUiRequest.store(4,std::memory_order_release);break;
	case 928: {const auto state=SkeetoBackgroundGetPlayback();if(state.available)SkeetoBackgroundSetPaused(!state.paused);break;}
	case 929: break;
	case 24: EngClientCmdUnrestricted("skeeto_background_reload"); break;
	case 26: CycleSoundVolStep(1); MainUiSharedSettingsChanged(); break;
	case 108: MainUiClearExpertPending(); MainUiOpenNative("SoloPlay"); break;
	case 200: case 204:
		g_mainUiFlyout=g_mainUiFlyout==(action==200 ? 8 : 9) ? -1 : action==200 ? 8 : 9;
		g_mainUiFlyAnchor=action; g_mainUiPressed=-1; g_mainUiFocus=g_mainUiFlyout<0 ? action : 300; break;
	case 205: MainUiOpenNative("GroupServer_coop"); break;
	case 206:
		g_mainUiFlyout=g_mainUiFlyout==10 || g_mainUiFlyout==11 ? -1 : 10;
		g_mainUiFlyAnchor=206; g_mainUiPressed=-1; g_mainUiFocus=g_mainUiFlyout<0 ? 206 : 300; break;
	case 207: EngClientCmdUnrestricted("snd_rebuildaudiocache"); break;
	case 201: MainUiOpenNative("Addons"); break;
	case 202: MainUiOpenNative("StatsAndAchievements"); break;
	case 203: MainUiOpenNative("Leaderboards_survival"); break;
	}
}
bool MainUiActionAllowed(int action,bool keyboard) {
 if(action>=10000&&action<50000)return !MainUiEditorActive()&&MainUiFriendHitAllowed(action);
	if (MainUiEditorActive()) return MainUiEditorHitAllowed(action);
	if(action==208)return true;
	if(action==528&&g_mainUiButtonLimit==512&&g_mainUiAppliedLayout.count>256)return false;
	if(g_mainUiFlyout==12)return (action>=330&&action<352)||action==318||action==319||action==320||action==321||(!keyboard&&action==g_mainUiCustomMenu);
	if(g_mainUiPanel==0 && g_mainUiFlyout>=0){auto* b=MainUiLayoutFind(action);if(b)action=b->action;}
	if ((action==15 || action==24) && (!g_optBackgroundEngine
		|| !g_backgroundCoreInitialized.load(std::memory_order_acquire)
		|| g_backgroundShutdownPending.load(std::memory_order_acquire))) return false;
	if(g_mainUiPanel==1&&(action==928||action==929)){const auto state=SkeetoBackgroundGetPlayback();if(!state.available||(action==929&&!state.seekable))return false;}
	if (g_mainUiFlyout>=0) return (action>=300 && action<316)
		|| (!keyboard && ((action>=100 && action<108) || action==200 || action==204 || action==206));
	if (g_mainUiPanel!=0 && ((action>=100 && action<=108) || action==1 || action==4 || action==5 || action==8 || action==208))
		return false;
	return true;
}
int MainUiFocusStep(int dir) {
	int eligible[kMainUiHitMax]{},n=0,selected=-1;
	for (int i=0;i<g_mainUiButtonCount && i<kMainUiHitMax;++i) {
		const int action=g_mainUiButtons[i].action;
		if (!MainUiActionAllowed(action,true)) continue;
		if (action==g_mainUiFocus) selected=n;
		eligible[n++]=action;
	}
	if (!n) return -1;
	if (selected<0) return eligible[dir<0 ? n-1 : 0];
	return eligible[(selected+(dir<0 ? n-1 : dir>0 ? 1 : 0))%n];
}
int MainUiHit(int x,int y) {
	for (int i=g_mainUiButtonCount-1;i>=0;--i) {
		const auto& b=g_mainUiButtons[i];
		if (!MainUiActionAllowed(b.action,false)) continue;
		if (x>=b.x0 && y>=b.y0 && x<b.x1 && y<b.y1) return b.action;
	}
	return -1;
}

bool MainUiMouse(int* mx, int* my) {
	POINT p{}; RECT rect{};
	if (!g_gameHwnd || !GetCursorPos(&p) || !ScreenToClient(g_gameHwnd, &p)
		|| !GetClientRect(g_gameHwnd, &rect) || rect.right <= 0 || rect.bottom <= 0) return false;
	*mx = MulDiv(p.x, g_mainUiSw, rect.right);
	*my = MulDiv(p.y, g_mainUiSh, rect.bottom);
	return *mx >= 0 && *my >= 0 && *mx < g_mainUiSw && *my < g_mainUiSh;
}
static void MainUiPollInput() {
	if(MainUiCaptureInput(g_mainUiInputSeed, g_mainUiHotkeySeed, g_mainUiTextRevision, MainUiSettingsChanged))return;
	const int keys[] = {VK_LBUTTON,VK_UP,VK_DOWN,VK_TAB,VK_RETURN,VK_ESCAPE,VK_LEFT,VK_RIGHT,0};
	bool down[9]{};
	for (int i=0;i<9;++i) down[i]=keys[i] && (GetAsyncKeyState(keys[i])&0x8000)!=0;
	if (g_mainUiInputSeed) {
		memcpy(g_mainUiKeys,down,sizeof(down)); g_mainUiInputSeed=false; return;
	}
	int mx=0,my=0;
	const bool mouse=MainUiMouse(&mx,&my);
	const int hit=mouse ? MainUiHit(mx,my) : -1;
    const int oldFocus=g_mainUiFocus;
	if (mouse && (mx!=g_mainUiMouseX || my!=g_mainUiMouseY)) g_mainUiMouseMode=true;
	g_mainUiMouseX=mx; g_mainUiMouseY=my;
	if (down[0] && !g_mainUiKeys[0]) {
		g_mainUiMouseMode=true; g_mainUiPressed=hit;
		if (MainUiSliderValue(hit)||MainUiCustomSlider(hit)||MainUiPlaybackSlider(hit)){g_mainUiFocus=hit;MainUiSound(true);}
	}
	if (down[0] && mouse && MainUiActionAllowed(g_mainUiPressed,false) && (MainUiSliderValue(g_mainUiPressed)||MainUiCustomSlider(g_mainUiPressed))) {if(MainUiCustomSlider(g_mainUiPressed))MainUiCustomSliderDrag(g_mainUiPressed,mx,false);else MainUiDragSlider(g_mainUiPressed,mx);}
	int action=-1;
	if(down[0]&&mouse&&MainUiActionAllowed(g_mainUiPressed,false)&&MainUiPlaybackSlider(g_mainUiPressed))MainUiPlaybackDrag(g_mainUiButtons,g_mainUiButtonCount,g_mainUiPressed,mx,false);
	if (!down[0] && g_mainUiKeys[0]) {
        if(mouse&&MainUiActionAllowed(g_mainUiPressed,false)&&MainUiPlaybackSlider(g_mainUiPressed))MainUiPlaybackDrag(g_mainUiButtons,g_mainUiButtonCount,g_mainUiPressed,mx,true);
        MainUiPlaybackCancelDrag();
        if(mouse&&(g_mainUiPressed==584||g_mainUiPressed==585))MainUiDragSlider(g_mainUiPressed,mx,true);
        if(mouse&&MainUiActionAllowed(g_mainUiPressed,false)&&MainUiCustomSlider(g_mainUiPressed))MainUiCustomSliderDrag(g_mainUiPressed,mx,true);
		if (hit>=0 && hit==g_mainUiPressed && !MainUiSliderValue(hit) && !MainUiCustomSlider(hit) && !MainUiPlaybackSlider(hit)) action=hit;
		else if (hit<0 && g_mainUiFlyout>=0) { g_mainUiFlyout=-1; g_mainUiFocus=g_mainUiFlyAnchor; }
		g_mainUiPressed=-1;
	}
	if ((down[1]&&!g_mainUiKeys[1]) || (down[2]&&!g_mainUiKeys[2]) || (down[3]&&!g_mainUiKeys[3])) {
		g_mainUiMouseMode=false;
		const int dir=down[1] || (down[3]&&(GetAsyncKeyState(VK_SHIFT)&0x8000)) ? -1 : 1;
		g_mainUiFocus=MainUiFocusStep(dir);
	}
	if ((down[6]&&!g_mainUiKeys[6]) || (down[7]&&!g_mainUiKeys[7])) {
		g_mainUiMouseMode=false;
		int* value=MainUiSliderValue(g_mainUiFocus);
		if(MainUiPlaybackSlider(g_mainUiFocus))MainUiPlaybackStep(g_mainUiFocus,down[6]?-1:1);
		else if(MainUiCustomSlider(g_mainUiFocus))MainUiCustomSliderSet(g_mainUiFocus,0,down[6]?-1:1,false,false);
		else if (value) {int next=*value+(down[6] ? -1 : 1)*MainUiSliderStep(g_mainUiFocus);if(g_mainUiFocus==584||g_mainUiFocus==585)MainUiNativeVolumeSet(g_mainUiFocus,next,true);else MainUiSetSlider(g_mainUiFocus,next);}
		else if (down[6] && g_mainUiFlyout>=0) { if(g_mainUiFlyout==12)MainUiCustomBack();else {g_mainUiFlyout=g_mainUiFlyout==11 ? 10 : -1; g_mainUiFocus=g_mainUiFlyout<0 ? g_mainUiFlyAnchor : 300;} }
		else if (down[7] && ((g_mainUiFocus>=100 && g_mainUiFocus<108) || g_mainUiFocus==200 || g_mainUiFocus==204 || g_mainUiFocus==206)) action=g_mainUiFocus;
	}
	if (down[4]&&!g_mainUiKeys[4]) {
		action=g_mainUiMouseMode && hit>=0 ? hit : g_mainUiFocus;
		g_mainUiMouseMode=false;
	}
	if (down[5]&&!g_mainUiKeys[5]) {
		if (g_mainUiFlyout>=0) { if(g_mainUiFlyout==12)MainUiCustomBack();else {g_mainUiFlyout=g_mainUiFlyout==11 ? 10 : -1; g_mainUiFocus=g_mainUiFlyout<0 ? g_mainUiFlyAnchor : 300;} action=-1; }
		else action=g_mainUiPanel ? 13 : 4;
	}

	memcpy(g_mainUiKeys,down,sizeof(down));
	if(g_mainUiFocus!=oldFocus && !g_mainUiMouseMode)MainUiSound(false);
	static int lastHover=-1;if(hit>=0 && hit!=lastHover && g_mainUiMouseMode)MainUiSound(false);lastHover=hit;
	if (action>=0){MainUiSound(true);MainUiDispatch(action);}
}
void MainUiPollInputBridge() { MainUiPollInput(); }

// Localized labels and versioned editor values, fitted once per content change.
// Fixed cache, bounded binary search, no allocation or recurring measurement.
void MainUiText(unsigned long font, int x, int y, COLORREF color, const wchar_t* text, int width, unsigned contentVersion, int* drawnWidth) {
	if(drawnWidth)*drawnWidth=0;
	if (!text || !text[0] || width <= 0) return;
	struct Fit { const wchar_t* source; unsigned long font; int width,drawnWidth; unsigned contentVersion; wchar_t text[192]; };
	static Fit cache[kMainUiLayoutMax*3]{};
	static unsigned next = 0;
	static int epoch = 0;
	static unsigned revision=0;static bool english=false;const bool language=g_uiEnglish.load(std::memory_order_relaxed);
	if (epoch != g_sktFontEpoch || revision != g_mainUiTextRevision || english!=language) {
		memset(cache,0,sizeof(cache)); epoch=g_sktFontEpoch; revision=g_mainUiTextRevision;english=language;next=0;
	}
	Fit* changed=nullptr;
	// Fixed open-addressed lookup; no allocations, the same cache capacity and
	// invalidation rules. Warm draws no longer walk every preceding text label.
	unsigned hash=(unsigned)(uintptr_t)text ^ (unsigned)font*0x9e3779b9u ^ (unsigned)width*0x85ebca6bu;
	hash^=hash>>16;hash*=0x7feb352du;hash^=hash>>15;
	const unsigned start=hash%(kMainUiLayoutMax*3);
	for(unsigned probe=0;probe<kMainUiLayoutMax*3;++probe){
		auto& item=cache[(start+probe)%(kMainUiLayoutMax*3)];
		if(!item.source){changed=&item;break;}
		if (item.source == text && item.font == font && item.width == width) {
			if(item.contentVersion==contentVersion){if(drawnWidth)*drawnWidth=item.drawnWidth;SurfTextAt(font,x,y,color,item.text); return;}
			changed=&item;break;
		}
	}
	auto& item = changed?*changed:cache[next++ % (kMainUiLayoutMax*3)];
	item.source = text; item.font = font; item.width = width; item.contentVersion=contentVersion;
	wcsncpy_s(item.text,text,_TRUNCATE);
	item.drawnWidth=SurfTextWFont(font,item.text);
	if (item.drawnWidth > width) {
		int lo = 0, hi = (int)wcslen(item.text);
		wchar_t trial[192]{};
		// Reserve one position for the ellipsis and one for the terminator.
		if (hi > 190) hi = 190;
		while (lo < hi) {
			const int n = (lo + hi + 1) / 2;
			wmemcpy(trial,item.text,n); trial[n] = 0x2026; trial[n+1] = 0;
			if (SurfTextWFont(font,trial) <= width) lo = n; else hi = n - 1;
		}
		item.text[lo] = 0x2026; item.text[lo+1] = 0;
		item.drawnWidth=SurfTextWFont(font,item.text);
		if (item.drawnWidth > width) {item.text[0] = 0;item.drawnWidth=0;}
	}
	if(drawnWidth)*drawnWidth=item.drawnWidth;
	SurfTextAt(font,x,y,color,item.text);
}
#include "ui_main/skeeto_mainui_widgets.h"
const MainUiHomeState g_mainUiHomeState{
	g_mainUiFonts, g_mainUiFontPx, g_mainUiButtons, g_mainUiButtonCount,
	g_mainUiSw, g_mainUiSh, g_mainUiBackdrop, g_mainUiUnderlay, g_mainUiMouseMode,
	g_mainUiPanel, g_mainUiFocus, g_mainUiPressed, g_mainUiFlyout, g_mainUiFlyAnchor,
	g_mainUiCustomMenu, g_mainUiCustomPage, g_mainUiInputSeed, g_mainUiNotice,
	g_mainUiPopupAt, g_mainUiResolving, g_mainUiTextRevision, g_optMainUiServerQuery,
};

bool MainUiEditorCopyLayout(MainUiLayoutSlot (&draft)[kMainUiLayoutMax], int& count, bool& decor) {
    if (!g_mainUiInputReady.load(std::memory_order_relaxed)) return false;
    memcpy(draft, g_mainUiAppliedLayout.slots, sizeof(draft));
    count = g_mainUiAppliedLayout.count;
    decor = !g_mainUiAppliedLayout.hideDecor;
    return true;
}

void MainUiEditorApplyLayout(const MainUiLayoutSlot (&draft)[kMainUiLayoutMax], int count, bool decor, bool resetBackdrop) {
    memcpy(g_mainUiAppliedLayout.slots, draft, sizeof(g_mainUiAppliedLayout.slots));
    g_mainUiAppliedLayout.count = count;
    g_mainUiAppliedLayout.hideDecor = !decor;
    if (resetBackdrop) g_mainUiBackdrop = 0;
}

void MainUiEditorEnterHome() {
    g_mainUiPanel = 0;
    g_mainUiFlyout = -1;
    g_mainUiFocus = kMainUiEditorHitBase;
    ++g_mainUiTextRevision;
}

void MainUiEditorLeaveHome() {
    g_mainUiInputSeed = true;
    g_mainUiPressed = -1;
    g_mainUiFocus = -1;
    g_mainUiPanel = 0;
    g_mainUiFlyout = -1;
    ++g_mainUiTextRevision;
}

void MainUiEditorInvalidateText() { ++g_mainUiTextRevision; }
int MainUiEditorButtonLimit() { return g_mainUiButtonLimit; }
int MainUiEditorBackdrop() { return g_mainUiBackdrop; }
bool MainUiEditorUnderlay() { return g_mainUiUnderlay.load(std::memory_order_relaxed); }
int MainUiEditorFocus() { return g_mainUiFocus; }
void MainUiEditorSetFocus(int action) { g_mainUiFocus = action; }

MainUiEditorView MainUiEditorGetView() {
    return {g_mainUiSw, g_mainUiSh, g_mainUiFonts[2],
        {g_mainUiFontPx[0], g_mainUiFontPx[1], g_mainUiFontPx[2], g_mainUiFontPx[3]}};
}

void MainUiEditorClearHits() { g_mainUiButtonCount = 0; }

void MainUiEditorAddHit(int x0, int y0, int x1, int y1, int action) {
    if (g_mainUiButtonCount < kMainUiHitMax)
        g_mainUiButtons[g_mainUiButtonCount++] = {x0, y0, x1, y1, action};
}

bool MainUiEditorResizeHit(int action, int x, int y) {
    for (int i = 0; i < g_mainUiButtonCount; ++i) {
        const auto& r = g_mainUiButtons[i];
        if (r.action == action && x >= r.x1 - 12 && y >= r.y1 - 12) return true;
    }
    return false;
}



