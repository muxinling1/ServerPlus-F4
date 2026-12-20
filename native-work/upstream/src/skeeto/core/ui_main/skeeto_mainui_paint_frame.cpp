#include "ui_main/skeeto_mainui_paint.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "bus/skeeto_proxy_bridge.h"
#include "platform/skeeto_background_externs.h"
#include "ui_esc/skeeto_escui_platform.h"
#include "ui_main/skeeto_mainui_editor_host.h"
#include "ui_main/skeeto_mainui_paint_state.h"
#include "ui_main/skeeto_mainui_shell_state.h"
#include "platform/skeeto_vgui_panel.h"
#include "shared/skeeto_runtime.h"
#include "ui_main/skeeto_mainui_editor.h"
#include "ui_main/skeeto_mainui_home_paint.h"
#include "ui_main/skeeto_mainui_home_view.h"
#include "ui_main/skeeto_mainui_shortcuts.h"

#include <cstring>

void MainUiGate(const char* reason) {
	g_mainUiGate = reason;
	// Console/focus transitions must not erase the actual last display blocker.
	if (strcmp(reason,"console") && strcmp(reason,"focus")) g_mainUiLastGate = reason;
}
bool MainUiHomeMatches() {
	return g_mainUiHome && !g_hvPanelFaulted
		&& HudVguiPanelIdentity(g_mainUiHome) == g_mainUiIdentity
		&& HudVguiParent(g_mainUiHome) == g_mainUiParent && !g_hvPanelFaulted;
}
static void MainUiFindHome(unsigned int p, int depth, int* budget, unsigned int* found, int* hits) {
	if (!p || !budget || *budget <= 0 || g_hvPanelFaulted) return;
	if (depth > 6) return; // A deep unrelated branch does not invalidate a found homepage.
	--*budget;
	if (!HudVguiIsVisible(p) || g_hvPanelFaulted) return;
	// L4D360UI::MainMenu resource fieldName and retail RTTI verified. Never
	// match InGameMainMenu / BasePanel or hide the whole GameUI root.
	if (!_stricmp(HudVguiName(p), "MainMenu")) {
		*found = p;
		++*hits;
		return;
	}
	const int n = HudVguiChildCount(p);
	if (n < 0 || n > 256) { *budget = 0; return; }
	if (depth == 6) return; // Search scope is the top six visible levels, not widget internals.
	for (int i = 0; i < n && *budget > 0 && !g_hvPanelFaulted; ++i)
		MainUiFindHome(HudVguiChild(p, i), depth + 1, budget, found, hits);
}
static bool MainUiEffectiveVisible(unsigned int p) {
	for (int i = 0; i < 12 && p; ++i) {
		if (!HudVguiIsVisible(p) || g_hvPanelFaulted) return false;
		p = HudVguiParent(p);
	}
	return !g_hvPanelFaulted; // Remaining ancestors exceeded budget: treat as visible.
}
static bool MainUiIsHomeAncestor(unsigned int p) {
	unsigned int cur = g_mainUiHome;
	for (int i = 0; i < 12 && cur && !g_hvPanelFaulted; ++i) {
		if (cur == p) return true;
		cur = HudVguiParent(cur);
	}
	return false;
}
static bool MainUiIsHomeDescendant(unsigned int p) {
	// Popup children of the owned homepage disappear with their parent. They
	// are not independent dialogs that should block replacement of that home.
	for (int i = 0; i < 12 && p && !g_hvPanelFaulted; ++i) {
		if (p == g_mainUiHome) return true;
		p = HudVguiParent(p);
	}
	return false;
}
static bool MainUiScanPopups() {
	using CountFn = int(__thiscall*)(void*);
	using GetFn = unsigned int(__thiscall*)(void*, int);
	using VisibleFn = bool(__thiscall*)(void*, unsigned int);
	using ChildrenFn = int(__thiscall*)(void*, unsigned int);
	auto count = (CountFn)VGet(g_surf, 76); // Retail VGUI_Surface031 popup vector count.
	auto get = (GetFn)VGet(g_surf, 77);
	auto visible = (VisibleFn)VGet(g_ipanel, kIPanelIsVisible);
	// Retail VGUI_Panel009: getters 33/34 read keyboard/mouse flag bits
	// 0x10/0x08. Engine's FocusOverlayPanel constructor disables both.
	auto keyboard = (VisibleFn)VGet(g_ipanel, kIPanelIsKeyboardInputEnabled);
	auto mouse = (VisibleFn)VGet(g_ipanel, kIPanelIsMouseInputEnabled);
	auto children = (ChildrenFn)VGet(g_ipanel, kIPanelGetChildCount);
	if (!count || !get || !visible || !keyboard || !mouse || !children
		|| !IsExec((void*)count) || !IsExec((void*)get) || !IsExec((void*)visible)
		|| !IsExec((void*)keyboard) || !IsExec((void*)mouse) || !IsExec((void*)children)) return false;
	g_mainUiModal = false;
	g_mainUiModalName[0] = g_mainUiModalClass[0] = 0;
	g_mainUiModalKeyboard = g_mainUiModalMouse = false;
	g_mainUiModalChildren = 0;
	g_mainUiPopupChecked = 0;
	__try {
		const int total = count(g_surf);
		g_mainUiPopupTotal = total;
		// The list includes dormant dialogs; its size is not evidence of a modal.
		// Same sanity ceiling as the existing background probe. Every registered
		// entry gets a cheap visibility test; only visible ones need parent/name
		// checks. Cache validated methods once, not VirtualQuery per hidden entry.
		if (total < 0 || total > 4096) {
			strcpy_s(g_mainUiModalName, "invalid popup count");
			return false;
		}
		for (int i = total - 1; i >= 0 && !g_hvPanelFaulted; --i) {
			const unsigned int p = get(g_surf, i);
			++g_mainUiPopupChecked;
			if (!p || !visible(g_ipanel,p)) continue;
			if (MainUiIsHomeAncestor(p) || MainUiIsHomeDescendant(p)) continue;
			if (!MainUiEffectiveVisible(p)) continue;
			const bool hasKeyboard = keyboard(g_ipanel,p), hasMouse = mouse(g_ipanel,p);
			const int childCount = children(g_ipanel,p);
			if (childCount < 0 || childCount > 1024) return false;
			// Noninteractive leaf overlays do not own a dialog. Keep unknown
			// containers blocking: their descendants may still receive input.
			if (!hasKeyboard && !hasMouse && childCount == 0) continue;
			const char* name = HudVguiName(p);
			const char* cls = HudVguiClass(p);
			if (g_hvPanelFaulted) return false;
			if (strstr(name, "Tooltip") || strstr(name, "ToolTip")
				|| strstr(cls, "Tooltip") || strstr(cls, "ToolTip")) continue;
			g_mainUiModal = true;
			strncpy_s(g_mainUiModalName, name[0] ? name : cls, _TRUNCATE);
			strncpy_s(g_mainUiModalClass, cls, _TRUNCATE);
			g_mainUiModalKeyboard = hasKeyboard; g_mainUiModalMouse = hasMouse;
			g_mainUiModalChildren = childCount;
			break;
		}
	} __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
	return !g_hvPanelFaulted;
}
// Paint-owned four HFonts, re-glyphed in place on size/epoch changes. This
// avoids the shared in-game font pool's 44px / nearest-size ceiling without
// allocating a font for every resolution or changing other HUDs' budgets.
static bool g_mainUiFontValid[4]{},g_mainUiFontTried[4]{};
static bool MainUiResizeFont(int i,int tall) {
 const int weight=i==2?500:700, flags=kFontFlagAntiAlias|kFontFlagDropShadow;
 if(!g_mainUiFontTried[i]){g_mainUiFontTried[i]=true;g_mainUiFonts[i]=SurfMakeGameFontRaw(tall,weight,flags);return g_mainUiFonts[i]!=0;}
 if(!g_mainUiFonts[i])return false;
 using GlyphFn=bool(__thiscall*)(void*,unsigned long,const char*,int,int,int,int,int,int,int);
 auto glyph=(GlyphFn)VGet(g_surf,kVmtSurfSetFontGlyphSet);
 if(!glyph||!IsExec((void*)glyph))return false;
 __try{return SurfApplyGlyphFace(g_surf,glyph,g_mainUiFonts[i],tall,weight,flags);}
 __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool MainUiEnsureFonts() {
 if(!g_surf||g_sktUiFontsHold)return false;
 const bool epochChanged=g_mainUiFontEpoch!=g_sktFontEpoch;
 const float a=(g_mainUiSw-48.f)/1040.f,b=(g_mainUiSh-48.f)/600.f;
 const float scale=g_mainUiTextAutoScale?(a<b?a:b):1.f;
 static const int px[]={44,22,14,30};bool ok=true,changed=false;
 for(int i=0;i<4;++i){int tall=(int)(px[i]*scale+.5f);tall=tall<12?12:tall>192?192:tall;tall=(tall+1)&~1;
  if(epochChanged||g_mainUiFontPx[i]!=tall){g_mainUiFontValid[i]=MainUiResizeFont(i,tall);g_mainUiFontPx[i]=tall;changed=true;}
  ok=ok&&g_mainUiFontValid[i];
 }
 g_mainUiFontEpoch=g_sktFontEpoch;if(changed)++g_mainUiTextRevision;
 return ok;
}
void MainUiBeforePaint(int mode) {
	MainUiMenuDiscoveryPump();
	g_mainUiDraw = false;
	const bool wasContext = g_mainUiMenuContext.load(std::memory_order_relaxed);
	if (!g_optMainMenuUi && !g_mainUiBackgroundOnly.load(std::memory_order_relaxed) && !wasContext && !g_mainUiOwned) return;
	g_mainUiUnderlay.store(false, std::memory_order_release);
	++g_mainUiPaintCount; g_mainUiPaintMode = mode;
	g_mainUiConnected = g_engine && EngConnected();
	g_mainUiInGame = g_engine && EngInGame();
	g_mainUiLoading = g_engine && EngDrawingLoading();
	const bool context = (g_optMainMenuUi || g_mainUiBackgroundOnly.load(std::memory_order_relaxed)) && g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn()
		&& g_engine && !g_mainUiConnected && !g_mainUiInGame && !g_mainUiLoading;
	g_mainUiMenuContext.store(context, std::memory_order_release);
	if (!context) {
        g_mainUiBackgroundOnly.store(false,std::memory_order_relaxed);
		if(MainUiEditorActive()) MainUiEditorAbort();
		MainUiRestore();
		g_mainUiHome = 0; g_mainUiIdentity = 0; g_mainUiParent = 0;
		g_mainUiSearchAt = 0; g_mainUiPopupAt = 0;
		g_mainUiPanel=0; g_mainUiFlyout=-1; g_mainUiPressed=-1; g_mainUiNotice=0;
		g_mainUiHotkeySeed = true;
		if (wasContext) { g_mainUiNative = false; g_mainUiFault = false; MenuForceClose(); }
		g_mainUiEditorRequested=false;g_mainUiShortcuts.capture=-1;
		MainUiGate(!g_optMainMenuUi ? "disabled" : !SkeetoFeaturesOn() ? "policy" : !g_engine ? "engine" : g_mainUiLoading ? "loading" : "connected-or-in-game");
		return;
	}
	if (!(mode & kPaintUiPanels)) { MainUiGate("paint-mode"); return; }
	g_mainUiInputReady.store(false, std::memory_order_release);
    if(g_mainUiQuitting){g_mainUiDraw=g_mainUiOwned;MainUiGate("quitting");return;}
	if (!g_gameHwnd || !IsWindow(g_gameHwnd)) g_gameHwnd = FindGameWindow();
	const bool foreground = g_gameHwnd && GetForegroundWindow() == g_gameHwnd;
	if (!foreground) { g_mainUiHotkeySeed=true;g_mainUiInputSeed=true;g_mainUiPressed=-1;MainUiEditorSuspendInput(); }
	if(foreground)MainUiShortcutsPumpBridge();
	const bool f8 = foreground && g_mainUiShortcuts.capture<0 && !MainUiEditorTextActive() && g_mainUiShortcuts.nativeKey && (GetAsyncKeyState(g_mainUiShortcuts.nativeKey) & 0x8000) != 0;
	const bool f9 = foreground && g_mainUiShortcuts.capture<0 && !MainUiEditorTextActive() && g_mainUiShortcuts.homeKey && (GetAsyncKeyState(g_mainUiShortcuts.homeKey) & 0x8000) != 0;
	const bool editKey=foreground&&g_mainUiShortcuts.capture<0&&!MainUiEditorTextActive()&&g_mainUiShortcuts.editorKey&&(GetAsyncKeyState(g_mainUiShortcuts.editorKey)&0x8000)!=0;
	const bool console = BackgroundConsoleOpen();
    if(g_mainUiBackgroundOnly.load(std::memory_order_relaxed)&&foreground&&!console){
        const bool esc=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;
        if(esc&&!g_mainUiBackgroundEsc){g_mainUiBackgroundOnly.store(false,std::memory_order_relaxed);g_mainUiRequest.store(1,std::memory_order_release);EngClientCmdUnrestricted("gameui_activate");}
        g_mainUiBackgroundEsc=esc;
    }

	if (!g_mainUiHotkeySeed) {
		if (f8 && !g_mainUiF8 && !console) MainUiShortcutRequest(0);
		if (f9 && !g_mainUiF9 && !console) MainUiShortcutRequest(1);
        if(editKey&&!g_mainUiEditorKeyDown&&!console)MainUiShortcutRequest(2);
	}
	g_mainUiHotkeySeed = !foreground; g_mainUiF8 = f8; g_mainUiF9 = f9;g_mainUiEditorKeyDown=editKey;
	// Suspend before the standard Steam overlay chord can produce click-through
	// user actions. Remain suspended until explicitly resumed by a configured key or command.
	if (foreground && !MainUiEditorActive() && !MainUiEditorTextActive() && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(VK_TAB) & 0x8000)) MainUiUseNative();
	const int request = foreground ? g_mainUiRequest.exchange(0, std::memory_order_acq_rel) : 0;
	if (request) {
		g_mainUiNative = request == 2;
        if(request==2)g_mainUiBackgroundOnly.store(false,std::memory_order_relaxed);
        if(request==4){if(MainUiEditorActive())MainUiEditorAbort();MenuForceClose();g_mainUiBackgroundEsc=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;}
		g_mainUiFlyout=-1; g_mainUiPressed=-1; g_mainUiInputSeed = true;
		if (request == 2) { if(MainUiEditorActive())MainUiEditorAbort(); MenuForceClose(); }
		if(request==3)g_mainUiEditorRequested=true;
        if(request==5&&MainUiEditorActive())MainUiEditorBack();
		if (request == 1 || request==3) { g_mainUiFault = false; g_mainUiSearchAt = 0; g_mainUiPopupAt = 0; }
	}
	if ((!g_mainUiBackgroundOnly.load(std::memory_order_relaxed)&&g_mainUiNative) || (!EngGameUiVisible()&&(foreground||!g_mainUiOwned))) {
		MainUiGate(g_mainUiNative ? "native" : "gameui-hidden"); MainUiRestore(); return;
	}
	if (g_mainUiFault || g_hvPanelFaulted) { MainUiGate("panel-fault"); MainUiRestore(); return; }
	if (!MenuEnsureSurf() || !HudVguiReady()) { MainUiGate("surface-or-ipanel"); MainUiRestore(); return; }
	if (!SurfEnsureDrawingFns()) { MainUiGate("drawing-api"); MainUiRestore(); return; }
	const DWORD now = GetTickCount();
	if (g_mainUiHome && !MainUiHomeMatches()) {
		g_mainUiOwned = false; g_mainUiHome = 0; g_mainUiSearchAt = 0;
	}
	if (!g_mainUiHome) {
		if (g_mainUiSearchAt && (LONG)(now - g_mainUiSearchAt) < 0) return;
		static DWORD firstDiscoveryAt=0;if(!firstDiscoveryAt)firstDiscoveryAt=now;g_mainUiSearchAt=now+((DWORD)(now-firstDiscoveryAt)<2000u?100u:500u);
		int budget = 192, hits = 0;
		unsigned int found = 0;
		g_mainUiSearchRoot = HudVguiEnginePanel(1);
		MainUiFindHome(g_mainUiSearchRoot, 0, &budget, &found, &hits);
		g_mainUiSearchVisited = 192 - budget; g_mainUiSearchHits = hits;
		if (hits != 1 || !found || !budget || g_hvPanelFaulted) {
			MainUiGate(g_hvPanelFaulted ? "panel-fault" : !g_mainUiSearchRoot ? "no-gameui-root" : !budget ? "search-budget" : hits > 1 ? "ambiguous-home" : "home-not-found"); return;
		}
		g_mainUiHome = found;
		g_mainUiIdentity = HudVguiPanelIdentity(found);
		g_mainUiParent = HudVguiParent(found);
		if (!g_mainUiIdentity || g_hvPanelFaulted) { g_mainUiHome = 0; MainUiGate("home-identity"); return; }
		void** layerSlot=nullptr;uintptr_t layerPaint=0;
		MainUiBackgroundLocateGameUiPaint(GetModuleHandleA("gameui.dll"),&layerSlot,&layerPaint);
	}
	if (!g_mainUiPopupAt || (LONG)(now - g_mainUiPopupAt) >= 0) {
		g_mainUiPopupAt = now + 100u;
		if (!MainUiScanPopups()) { g_mainUiFault = true; MainUiGate("popup-api"); MainUiRestore(); return; }
	}
	const bool blocked = console || g_mainUiModal || !foreground;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 640 || sh < 360) { MainUiGate("screen-size"); MainUiRestore(); return; }
	if (sw != g_mainUiSw || sh != g_mainUiSh) {
		g_mainUiInputSeed = true; g_mainUiPressed = -1;
		g_mainUiSw = sw; g_mainUiSh = sh;
	}
	if (!MainUiEnsureFonts()) { MainUiGate("fonts"); MainUiRestore(); return; }
	const bool visible = HudVguiIsVisible(g_mainUiHome);
	if (g_hvPanelFaulted) { g_mainUiFault = true; MainUiRestore(); return; }
	if (!visible && !g_mainUiOwned) { MainUiGate("home-hidden"); return; } // Native manager has not opened home yet.
	if (visible) {
		HudVguiSetVisible(g_mainUiHome, false);
		const bool stillVisible = HudVguiIsVisible(g_mainUiHome);
		if (g_hvPanelFaulted) { g_mainUiFault = true; MainUiRestore(); return; }
		if (stillVisible) { MainUiGate("home-hide-rejected"); MainUiRestore(); return; }
		g_mainUiOwned = true;
		++g_mainUiHideCount;
	}
	g_mainUiDraw = g_mainUiOwned;
	g_mainUiUnderlay.store(g_mainUiDraw && (console || g_mainUiModal), std::memory_order_release);
	if (blocked) { g_mainUiInputSeed=true; g_mainUiPressed=-1; MainUiEditorSuspendInput(); }
	MainUiGate(!foreground ? "focus-input-paused" : g_mainUiUnderlay ? (console ? "console-underlay" : "popup-underlay") : g_mainUiDraw ? "ready" : "home-not-owned");
	g_mainUiInputReady.store(g_mainUiDraw && !blocked, std::memory_order_release);
    if(g_mainUiEditorRequested && g_mainUiDraw && !blocked){g_mainUiEditorRequested=false;MainUiEditorBegin();}
}
void MainUiPrepareLayer() {
	if (g_mainUiUnderlay) {
		if (!MainUiBackgroundInstallGameUiHook()) {
			MainUiRestore(); MainUiGate("underlay-unavailable");
		}
	} else if (!g_backgroundWasMenuActive || !g_optBackgroundEngine || !g_backgroundCoreInitialized.load(std::memory_order_acquire)
		|| g_backgroundShutdownPending.load(std::memory_order_acquire)) {
		MainUiBackgroundRemoveGameUiHook();
	}
}
void MainUiPaintUnderlay() {
	if (g_mainUiBackgroundOnly.load(std::memory_order_relaxed) || !g_mainUiUnderlay || !g_mainUiDraw || !g_run.load(std::memory_order_relaxed)
		|| !SkeetoFeaturesOn() || !g_optMainMenuUi) return;
	// Native PaintBackground already owns the Surface context. Do not begin/end
	// another one or poll input; foreground native controls retain their input.
	SurfFillFlush(); SurfDrawColorInvalidate();
	MainUiDrawHome(false); ++g_mainUiDrawCount;
	SurfFillFlush(); SurfDrawColorInvalidate();
}
void MainUiPaintStartup(int mode){
 if(g_mainUiBackgroundOnly.load(std::memory_order_relaxed)||!g_mainUiDraw||g_mainUiUnderlay||!(mode&kPaintUiPanels))return;
 SurfFillFlush();SurfDrawingLease drawing;if(!drawing.ready)return;SurfDrawColorInvalidate();MainUiDrawHome(false);++g_mainUiDrawCount;
 SurfFillFlush();SurfDrawColorInvalidate();
}
void MainUiAfterPaint(int mode) {
    if(g_mainUiBackgroundOnly.load(std::memory_order_relaxed))return;
	if (g_mainUiUnderlay) return; // Drawn beneath native panels, never over them.
	if (!g_mainUiDraw || !(mode & kPaintUiPanels)) return;
	if (g_mainUiFontEpoch != g_sktFontEpoch && !MainUiEnsureFonts()) { MainUiRestore(); return; }
	SurfFillFlush();
	SurfDrawingLease drawing;
	if (!drawing.ready) return;
	SurfDrawColorInvalidate();
	if(!g_mainUiInputReady.load(std::memory_order_acquire)){if(g_menuVisible&&!g_menuParked)MainUiMenuPaintEngine();else MainUiDrawHome(false);++g_mainUiDrawCount;SurfFillFlush();SurfDrawColorInvalidate();return;}
	MainUiMenuPollPaintKeys(); MainUiMenuTick();
	if (g_menuVisible && !g_menuParked) {
		g_mainUiInputSeed = true; g_mainUiPressed = -1;
		MainUiMenuPaintEngine();
		++g_mainUiDrawCount;
	} else if (g_mainUiDraw) {
		MainUiDrawHome(true); // Hit regions only; no dry-pass drawing/measurement.
		if(!MainUiEditorActive())g_mainUiFocus=MainUiFocusStep(0);
		if(MainUiEditorActive())MainUiEditorPoll();else MainUiPollInputBridge();
		if (g_mainUiDraw && !g_menuVisible) { MainUiDrawHome(false); ++g_mainUiDrawCount; }
		else if (g_menuVisible) { MainUiMenuPaintEngine(); ++g_mainUiDrawCount; }
	}
	SurfFillFlush();
	SurfDrawColorInvalidate();
}
