#include "bus/commands/skeeto_skcmd_register.h"
#include "bus/commands/skeeto_skcmd_decls.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_fcvar_bits.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "view/skeeto_freecam_fpb.h"
#include "view/skeeto_tps_aim.h"
#include "ui_esc/skeeto_escui_editor.h"
#include "nativeui/skeeto_nativeui_commands.h"
#include "tab/skeeto_tab_input.h"
#include "hud/satellite/skeeto_memory_hud.h"
#include "clientux/system/skeeto_memprobe_runtime.h"
#include "clientux/system/skeeto_crash_guard_runtime.h"
#include "clientux/system/skeeto_skt_cvar.h"
#include "clientux/combat/skeeto_cf_feedback_runtime.h"
#include <atomic>
#include <cstdlib>
#include <cstring>

extern bool g_needDefaultMenuBind;
extern void* g_engine;

// Called only by the bootstrap worker. The native constructor may enqueue
// the object before ICvar has linked it; storage therefore survives a missing
// immediate lookup, and the same name must not be constructed twice.
struct OwnedEngineCommand {
	const char* name;
	void* callback;
	void* object;
};
static OwnedEngineCommand g_ownedEngineCommands[128]{};
static unsigned g_ownedEngineCommandCount = 0;
static unsigned g_engineCommandWarnings = 0;
static void* g_skeetoMenuCmd = nullptr;
static std::atomic_bool g_skeetoMenuCmdReady{false};
static uintptr_t g_conCmdCtor = 0;

static void WarnCommandRegistration(const char* name, const char* reason) {
	if (g_engineCommandWarnings >= 12) return;
	++g_engineCommandWarnings;
	Log("WARN: cmd '%s' not confirmed: %s", name, reason);
}

void* RegisterEngineCommand(const char* name, void* cb, const char* help) {
	if (!g_cvar || !name || !name[0] || !cb) return nullptr;
	// ICvar007: FindCommandBase sees every name; FindCommand only returns commands.
	using FindFn = void*(__thiscall*)(void*, const char*);
	const auto findBase = (FindFn)VGet(g_cvar, 10);
	const auto findCommand = (FindFn)VGet(g_cvar, 14);
	if (!findBase || !findCommand || !IsExec((void*)findBase) || !IsExec((void*)findCommand)) {
		WarnCommandRegistration(name, "ICvar lookup unavailable");
		return nullptr;
	}

	const OwnedEngineCommand* owned = nullptr;
	for (unsigned i = 0; i < g_ownedEngineCommandCount; ++i) {
		if (_stricmp(g_ownedEngineCommands[i].name, name) == 0) {
			owned = &g_ownedEngineCommands[i];
			break;
		}
	}
	void* existing = findBase(g_cvar, name);
	if (existing) {
		if (owned && existing == owned->object && cb == owned->callback
			&& findCommand(g_cvar, name) == existing)
			return existing;
		WarnCommandRegistration(name, "name already owned by a different entry");
		return nullptr;
	}
	if (owned) return nullptr; // Existing construction may still be queued by client.dll.

	if (!g_conCmdCtor) {
		const char* ctorPat =
			"55 8B EC 8B 45 0C 53 33 DB 56 8B F1 8B 4D 18 80 4E 20 02 89 46 18 8A 46";
		g_conCmdCtor = FindPat("client.dll", ctorPat);
	}
	if (!g_conCmdCtor || !IsExec((void*)g_conCmdCtor)) {
		WarnCommandRegistration(name, "ConCommand constructor unavailable");
		return nullptr;
	}
	if (g_ownedEngineCommandCount >= sizeof(g_ownedEngineCommands) / sizeof(g_ownedEngineCommands[0])) {
		WarnCommandRegistration(name, "owned command table full");
		return nullptr;
	}
	void* mem = calloc(1, 96);
	if (!mem) return nullptr;
	g_ownedEngineCommands[g_ownedEngineCommandCount++] = {name, cb, mem};
	using CtorFn = void(__thiscall*)(void*, const char*, void*, const char*, int, int);
	((CtorFn)g_conCmdCtor)(mem, name, cb, help, kFCvarClientCmdCanExecute, 0);
	if (findCommand(g_cvar, name) != mem) {
		WarnCommandRegistration(name, "native registry did not return the constructed command");
		return nullptr;
	}
	Log("cmd '%s' registered ctor=%p cmd=%p", name, (void*)g_conCmdCtor, mem);
	return mem;
}

void RegisterSkeetoMenuCommand() {
	if (g_skeetoMenuCmd) return;
	if (!g_cvar) {
		Log("skeeto_menu: skip (no ICvar)");
		return;
	}
	g_skeetoMenuCmd = RegisterEngineCommand("skeeto_menu", (void*)&SkCmd_SkeetoMenu,
		"Toggle Skeeto menu (bind <key> skeeto_menu)");
	g_skeetoMenuCmdReady.store(g_skeetoMenuCmd != nullptr, std::memory_order_release);
    RegisterEngineCommand("skeeto_viewmodel_mirror", (void*)&SkCmd_ViewModelMirror, "Control global full-viewmodel mirroring: 0|1|toggle selects global mode; bind supported");
	RegisterEngineCommand("skeeto_freecam", (void*)&SkCmd_FreeCam,
		"Free camera flight toggle; 0|1|toggle|status (bindable)");
	RegisterEngineCommand("skeeto_tps_aim", (void*)&SkCmd_TpsAim,
		"Centered third-person aim: 0|1|status; no argument reports status");
	RegisterEngineCommand("skeeto_hold_semiauto", (void*)&SkCmd_HoldSemi,
		"Hold primary attack for semi-auto weapons: 0|1|status; no argument reports status");
	RegisterEngineCommand("skeeto_mainmenu_native",(void*)&SkCmd_MainMenuNative,"Show stock main menu; bind/unbind supported");
	RegisterEngineCommand("skeeto_escmenu",(void*)&SkCmd_EscMenuUi,"Custom in-game ESC menu: 0|1|home|native|edit|status");
    RegisterEngineCommand("skeeto_escmenu_native",(void*)&SkCmd_EscMenuNative,"Open native ESC menu; bindable");
    RegisterEngineCommand("skeeto_escmenu_home",(void*)&SkCmd_EscMenuHome,"Open Skeeto ESC menu; bindable");
    RegisterEngineCommand("skeeto_escmenu_edit",(void*)&SkCmd_EscMenuEdit,"Open ESC layout editor; bindable");
    RegisterEngineCommand("skeeto_mainmenu_home",(void*)&SkCmd_MainMenuHome,"Show Skeeto main menu; bind/unbind supported");
    RegisterEngineCommand("skeeto_mainmenu_edit",(void*)&SkCmd_MainMenuEdit,"Toggle main-menu editor; bind/unbind supported");
    RegisterEngineCommand("skeeto_mainmenu_bg_rgb",(void*)&SkCmd_MainMenuBgRgb,"Set uniform panel color: R G B (0-255) | reset");
	RegisterEngineCommand("skeeto_mainmenu_background", (void*)&SkCmd_MainMenuBackground, "Hide both homepages temporarily; 0|1, Esc restores menus");
	RegisterEngineCommand("skeeto_mainmenu", (void*)&SkCmd_MainMenuUi,
		"Experimental homepage: 0|1|home|native|edit|status; customize shortcuts in Homepage settings");
	RegisterEngineCommand("skeeto_acid_outline_toggle", (void*)&SkCmd_AcidOutlineToggle,
		"Toggle client-side spit acid outline estimate; optional 0|1 (bindable)");
	RegisterEngineCommand("skeeto_bug_toggle", (void*)&SkCmd_BugToggle,
		"Toggle invincible bug spot display. Listen host only. Usage: skeeto_bug_toggle [0|1].");
	RegisterEngineCommand("skeeto_bug_teleport", (void*)&SkCmd_BugTeleport,
		"Teleport to the nearest invincible bug spot. Listen host only; turn the spots on first.");
	RegisterEngineCommand("skeeto_supply_scan", (void*)&SkCmd_SupplyScan,
		"Pulse a supply scan around you; bindable, no arguments");
	RegisterEngineCommand("skeeto_hud_pause",(void*)&SkCmd_HudPause,"Pause/resume HUD drawing and sampling; optional 0|1");
	RegisterEngineCommand("skeeto_hud_toggle", (void*)&SkCmd_HudToggle,
		"Toggle all Skeeto custom HUD visibility; optional 0|1 means show|hide");
	RegisterEngineCommand("skeeto_ems_hud_toggle", (void*)&SkCmd_EmsHudToggle,
		"Toggle EMS script HUD visibility; optional 0|1 means show|hide");
	RegisterEngineCommand("skeeto_nav", (void*)&SkCmd_Navigation,
		"Toggle Skeeto navigation and supplies; optional 0|1");
	RegisterEngineCommand("skeeto_supply_radar", (void*)&SkCmd_SupplyRadar,
		"Toggle independent supply radar; optional 0|1|status");
	RegisterEngineCommand("skeeto_supply_radar_edit", (void*)&SkCmd_SupplyRadarEdit,
		"Edit one enabled radar item layout: label 1..34; edits apply live, Enter/Esc exits");
	RegisterEngineCommand("skeeto_nav_reload", (void*)&SkCmd_NavigationReload,
		"Reload current map NAV for Skeeto navigation");
	RegisterEngineCommand("skeeto_nav_goal", (void*)&SkCmd_NavigationGoal,
		"Cycle safehouse candidates; optional auto|1..N (bindable)");
	RegisterEngineCommand("skeeto_ui_reload", (void*)&SkCmd_UiReload,
		"Rebuild Skeeto fonts and UI texture binds once (no display-mode bounce)");
	RegisterEngineCommand("skeeto_ui_videomode_reload", (void*)&SkCmd_UiVideomodeReload,
		"Bounce display mode once, then rebuild Skeeto fonts after settle");
	RegisterEngineCommand("skeeto_world_hud_toggle", (void*)&SkCmd_WorldHudToggle,
		"Toggle all Skeeto world HUD visibility; optional 0|1 means show|hide");
	RegisterEngineCommand("skeeto_tank_prop_outline", (void*)&SkCmd_TankPropOutline, "Toggle coop Tank hittable outlines while a Tank is alive; optional 0|1");
	RegisterEngineCommand("skeeto_tank_outline", (void*)&SkCmd_TankBodyOutline, "Toggle coop living Tank outlines; optional 0|1");
	RegisterEngineCommand("skeeto_witch_outline", (void*)&SkCmd_WitchOutline, "Toggle coop living Witch outlines; optional 0|1");
	RegisterEngineCommand("skeeto_laser_outline", (void*)&SkCmd_LaserOutline, "Toggle persistent outlines on pickable laser sights; optional 0|1");
	RegisterEngineCommand("skeeto_interact_scan", (void*)&SkCmd_InteractScan, "Pulse interactable outlines around you; enable in menu first");
	RegisterEngineCommand("skeeto_xhair_toggle", (void*)&SkCmd_XhairToggle,
		"Toggle all Skeeto crosshair visibility; optional 0|1 means show|hide");
	RegisterEngineCommand("skeeto_character_change", (void*)&SkCmd_CharacterChangeToggle,
		"Toggle local listen-server character changing; optional 0|1");
	RegisterEngineCommand("skeeto_character", (void*)&SkCmd_Character,
		"Change local character: nick|rochelle|coach|ellis|bill|zoey|francis|louis");
	RegisterEngineCommand("skeeto_glow_nick", (void*)&SkCmd_GlowNick, "Nick glow: R G B | preset | default");
	RegisterEngineCommand("skeeto_glow_rochelle", (void*)&SkCmd_GlowRochelle, "Rochelle glow: R G B | preset | default");
	RegisterEngineCommand("skeeto_glow_coach", (void*)&SkCmd_GlowCoach, "Coach glow: R G B | preset | default");
	RegisterEngineCommand("skeeto_glow_ellis", (void*)&SkCmd_GlowEllis, "Ellis glow: R G B | preset | default");
	RegisterEngineCommand("skeeto_plugins",(void*)&SkCmd_Plugins,"Optional DLL platform: open|status|on|off|refresh; startup setting requires restart");
	RegisterEngineCommand("skeeto_chat_ui",(void*)&SkCmd_ChatUi,"Native chat style: on|off|reset|set <key> <integer>|color <target> R G B");
	RegisterEngineCommand("skeeto_console_ui",(void*)&SkCmd_ConsoleUi,"Native console style: on|off|reset|set <key> <integer>|color <target> R G B");
	RegisterEngineCommand("skeeto_world_names_color",(void*)&SkCmd_WorldNamesColor,"Survivor name color: R G B (0..255) | default");
	RegisterEngineCommand("skeeto_world_names_size",(void*)&SkCmd_WorldNamesSize,"Survivor name size: 12..22 | default");
	RegisterEngineCommand("skeeto_glow_bill", (void*)&SkCmd_GlowBill, "Bill glow: R G B | preset | default");
	RegisterEngineCommand("skeeto_glow_zoey", (void*)&SkCmd_GlowZoey, "Zoey glow: R G B | preset | default");
	RegisterEngineCommand("skeeto_glow_francis", (void*)&SkCmd_GlowFrancis, "Francis glow: R G B | preset | default");
	RegisterEngineCommand("skeeto_glow_louis", (void*)&SkCmd_GlowLouis, "Louis glow: R G B | preset | default");
	RegisterEngineCommand("skeeto_bot_names", (void*)&SkCmd_BotNamesToggle,
		"Enable or disable custom survivor BOT names: 1|0");
	RegisterEngineCommand("skeeto_bot_name_nick", (void*)&SkCmd_BotNameNick, "Set Nick BOT name: \"name\" | reset");
	RegisterEngineCommand("skeeto_bot_name_rochelle", (void*)&SkCmd_BotNameRochelle, "Set Rochelle BOT name: \"name\" | reset");
	RegisterEngineCommand("skeeto_bot_name_coach", (void*)&SkCmd_BotNameCoach, "Set Coach BOT name: \"name\" | reset");
	RegisterEngineCommand("skeeto_bot_name_ellis", (void*)&SkCmd_BotNameEllis, "Set Ellis BOT name: \"name\" | reset");
	RegisterEngineCommand("skeeto_bot_name_bill", (void*)&SkCmd_BotNameBill, "Set Bill BOT name: \"name\" | reset");
	RegisterEngineCommand("skeeto_bot_name_zoey", (void*)&SkCmd_BotNameZoey, "Set Zoey BOT name: \"name\" | reset");
	RegisterEngineCommand("skeeto_bot_name_francis", (void*)&SkCmd_BotNameFrancis, "Set Francis BOT name: \"name\" | reset");
	RegisterEngineCommand("skeeto_bot_name_louis", (void*)&SkCmd_BotNameLouis, "Set Louis BOT name: \"name\" | reset");
	RegisterEngineCommand("skeeto_spotlight", (void*)&SkCmd_Spotlight,
		"Toggle client-only Spotlight Vision (bind <key> skeeto_spotlight)");
	RegisterEngineCommand("skeeto_spotlight_brightness", (void*)&SkCmd_SpotlightBrightness,
		"Spotlight brightness percent (20-200)");
	RegisterEngineCommand("skeeto_spotlight_radius", (void*)&SkCmd_SpotlightRadius,
		"Spotlight radius in Source units (250-1200)");
	RegisterEngineCommand("skeeto_spotlight_color", (void*)&SkCmd_SpotlightColor,
		"Spotlight color: R G B (0-255)");
	RegisterEngineCommand("skeeto_tab_board_bg_rgb", (void*)&SkCmd_TabBoardBgRgb,
		"Set TAB board panel custom background RGB: R G B (0-255)");
	RegisterEngineCommand("skeeto_chapter_stats_bg_rgb", (void*)&SkCmd_ChapterStatsBgRgb,
		"Set chapter stats panel custom background RGB: R G B (0-255)");
	RegisterEngineCommand("skeeto_background_toggle", (void*)&SkCmd_BackgroundToggle,
		"Toggle Skeeto main-menu Background Engine");
	RegisterEngineCommand("skeeto_background_reload", (void*)&SkCmd_BackgroundReload,
		"Rescan skeeto/backgrounds from GAME/VPK search paths");
	RegisterEngineCommand("skeeto_background_next", (void*)&SkCmd_BackgroundNext,
		"Switch to the next discovered Skeeto background");
	RegisterEngineCommand("skeeto_background_pause", (void*)&SkCmd_BackgroundPause,
		"Pause/resume main-menu MP4: no argument toggles, 1 pauses, 0 resumes");
	RegisterEngineCommand("skeeto_render_probe", (void*)&SkCmd_RenderProbe,
		"Sample EnginePaint vs Skeeto paint time for 10 seconds (or: off)");
	RegisterEngineCommand("skeeto_dump_render_state", (void*)&SkCmd_DumpRenderState,
		"Dump bounded Skeeto render/VGUI/map-transition diagnostics");
	RegisterEngineCommand("skt_cvar", (void*)&SkCmd_Cvar,
		"Get or set a ConVar without sv_cheats: skt_cvar <name> [value]");
	RegisterEngineCommand("skeeto_cvar", (void*)&SkCmd_Cvar,
		"Alias of skt_cvar");
	RegisterEngineCommand("skt_cfg", (void*)&SkCmd_Cfg,
		"Skeeto Config Override: on|off|list|next|prev|apply|reload|set <name>");
	RegisterEngineCommand("skeeto_cfg", (void*)&SkCmd_Cfg,
		"Alias of skt_cfg");
	RegisterEngineCommand("skt_cfg_next", (void*)&SkCmd_CfgNext,
		"Next Config Override preset and exec (bindable)");
	RegisterEngineCommand("skt_cfg_prev", (void*)&SkCmd_CfgPrev,
		"Previous Config Override preset and exec (bindable)");
	RegisterEngineCommand("skt_cfg_apply", (void*)&SkCmd_CfgApply,
		"Exec current Config Override preset (bindable)");
	RegisterEngineCommand("+skeeto_tab", (void*)&SkCmd_TabDown,
		"Skeeto-first TAB board; double tap shows vanilla scoreboard (bind TAB +skeeto_tab)");
	RegisterEngineCommand("-skeeto_tab", (void*)&SkCmd_TabUp,
		"Release for +skeeto_tab");
	RegisterEngineCommand("+skeeto_tab_vanilla", (void*)&SkCmd_TabVanillaDown,
		"Vanilla-first TAB scoreboard; double tap shows Skeeto board (bind TAB +skeeto_tab_vanilla)");
	RegisterEngineCommand("-skeeto_tab_vanilla", (void*)&SkCmd_TabVanillaUp,
		"Release for +skeeto_tab_vanilla");
	RegisterEngineCommand("+skeeto_chapterstats", (void*)&SkCmd_ChapStatsDown,
		"Hold to show this chapter's Skeeto stats panel (needs the chapter stats option)");
	RegisterEngineCommand("-skeeto_chapterstats", (void*)&SkCmd_ChapStatsUp,
		"Release for +skeeto_chapterstats");
	RegisterEngineCommand("skeeto_clear_datacache", (void*)&MemoryHudCmdClearDatacache,
		"Clear unlocked game datacache on the game thread (may hitch). No L4N required.");
	RegisterEngineCommand("skeeto_crashguard_status", (void*)&SkCmd_CrashGuardStatus,
		"Read-only report of crashguard launch choices, patch state and live datacache/index-buffer capacity.");
	RegisterEngineCommand("skeeto_memprobe", (void*)&SkCmd_MemProbe,
		"Report Skeeto VirtualQuery count/cost and guarded-read faults per call site since the last report, then reset.");
	RegisterEngineCommand("skeeto_fast_load", (void*)&SkCmd_FastLoad,
		"Loading settings: no arguments lists names and states. Use <name> to inspect, <name> on|off to change one, or a legacy mask (0-1048575). Uses normal settings save timing.");
	RegisterEngineCommand("skeeto_load_probe", (void*)&SkCmd_LoadProbe,
		"Loading/path diagnostics: 0|1|reset|status; in-memory counters, session-only toggles.");
	RegisterEngineCommand("skeeto_cache_status", (void*)&SkCmd_CacheStatus,
		"Report cache offload launch state, live cold bytes, host mapping and restore/reclaim counters.");
	RegisterEngineCommand("skeeto_cache_reclaim", (void*)&SkCmd_CacheReclaim,
		"Request bounded reclamation of Skeeto's cold offloaded cache; other caches remain unchanged.");
	RegisterEngineCommand("skeeto_chapstats_score_reload", (void*)&SkCmd_ChapStatsScoreReload,
		"Reload chapter-stats score weights from skeeto_chapstats_score.ini");
	RegisterEngineCommand("skeeto_cf_feedback", (void*)&SkCmd_CfFeedback,
		"CF bio/challenge feedback: arena|bio|challenge|status");
	RegisterEngineCommand("skeeto_cf_boost", (void*)&SkCmd_CfBoost,
		"Challenge mode energy boost request");
	// 三个界面直达命令，供控制台 bind 到任意按键；再按一次（停留在该页时）即关闭。
	RegisterEngineCommand("skeeto_feedback_picker", (void*)&SkCmd_FeedbackPicker,
		"Open the free feedback picker page directly (bindable)");
	RegisterEngineCommand("skeeto_cf_hud", (void*)&SkCmd_CfHudPage,
		"Open the CF bio/challenge feedback page directly (bindable)");
	RegisterEngineCommand("skeeto_cf_xhair", (void*)&SkCmd_CfXhairPage,
		"Open the CF crosshair settings page directly (bindable)");
}

void EnsureDefaultMenuBind() {
	if (!g_optForceMenuBind) return;
	if (!g_needDefaultMenuBind || g_menuDefaultBindDone) return;
	if (!g_engine || !g_skeetoMenuCmdReady.load(std::memory_order_acquire)) return;
	EngClientCmd("bind [ \"skeeto_menu\"");
	g_menuDefaultBindDone = true;
	g_needDefaultMenuBind = false;
	SaveSettings();
	Log("menu: first-run bind [ \"skeeto_menu\"");
}

