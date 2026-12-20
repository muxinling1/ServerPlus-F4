#include "hud/ammo/skeeto_weapon_capacity.h"
#include "shared/skeeto_animation_clock.h"
#include "view/skeeto_scene_view.h"
#include "clientux/combat/skeeto_damage_kill_hud.h"
#include "hud/signal/skeeto_signal_hud.h"
#include "bus/skeeto_client_runtime.h"
#include "tab/skeeto_tab_input.h"
#include "tab/skeeto_tab_board_state.h"
#include "tab/skeeto_tab_board.h"
#include "clientux/music/skeeto_last_music.h"
#include "clientux/music/skeeto_safe_music.h"
#include "settings/skeeto_fast_load_settings.h"
#include "settings/skeeto_chapstats_settings.h"
#include "chapstats/skeeto_chapstats_score_config.h"
#include "clientux/loading/skeeto_load_chat.h"
#include "chapstats/skeeto_chapstats_model.h"
#include "chapstats/skeeto_chapstats_native.h"
#include "chapstats/skeeto_chapstats_panel.h"
#include "chapstats/skeeto_chapstats_panel_assets.h"
#include "chapstats/skeeto_chapstats_paint.h"
#include "chapstats/skeeto_chapstats_roster.h"
#include "chapstats/skeeto_checkpoint_stats.h"
#include "chapstats/skeeto_chapstats_lifecycle.h"
#include "chapstats/skeeto_chapstats_lifecycle_host.h"
#include "chapstats/skeeto_chapstats_display.h"
#include "chapstats/skeeto_chapstats_event_state.h"
#include "chapstats/skeeto_chapstats_events.h"
#include "hud/satellite/skeeto_chapstats_score_hud.h"
#include "chapstats/skeeto_chapstats_events_host.h"
#include "shared/skeeto_idle_externs.h"
#include "clientux/system/skeeto_idle_flashlight.h"
#include "clientux/scan/skeeto_acid_outline.h"
#include "clientux/system/skeeto_throw_land.h"
#include "clientux/system/skeeto_tank_predict.h"
#include "hud/world/skeeto_tank_rock_path.h"
#include "clientux/system/skeeto_no_corpse.h"
#include "clientux/system/skeeto_screenfade.h"
#include "clientux/system/skeeto_screenfade_externs.h"
#include "clientux/system/skeeto_script_extras.h"
#include "clientux/system/skeeto_tongue_cut.h"
#include "clientux/system/skeeto_tongue_cut_externs.h"
#include "clientux/system/skeeto_sound_volume_defs.h"
#include "clientux/system/skeeto_hold_to_fire.h"
#include "clientux/system/skeeto_hold_to_fire_externs.h"
#include "view/skeeto_tps_aim.h"
#include "view/skeeto_cf_xhair.h"
#include "clientux/combat/skeeto_stagger_hud.h"
#include "clientux/combat/skeeto_stagger_hud_externs.h"
#include "clientux/combat/skeeto_throw_notice.h"
#include "menu/pages/skeeto_feedback_picker.h"
#include "clientux/combat/skeeto_cf_feedback_runtime.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "view/skeeto_freecam_fpb.h"
#include "killfeed/skeeto_killfeed_mod.h"
#include "hud/team/skeeto_mate_alert.h"
#include "hud/team/skeeto_mate_alert_externs.h"
#include "hud/satellite/skeeto_voice_hud.h"
#include "hud/satellite/skeeto_voice_hud_externs.h"
#include "settings/skeeto_memory_si_settings.h"
#include "hud/satellite/skeeto_si_presence_hud.h"
#include "hud/satellite/skeeto_memory_hud.h"
#include "clientux/system/skeeto_laser_round.h"
#include "shared/skeeto_recv_proxy.h"
#include "platform/skeeto_player_resource.h"
#include "tab/skeeto_tab_avatar.h"
#include "platform/skeeto_vgui_panel.h"
#include "hud/satellite/skeeto_stock_hud.h"
#include "hud/world/skeeto_tank_notice_hud.h"
#include "hud/world/skeeto_route_progress_hud.h"
#include "hud/world/skeeto_director_phase_hud.h"
#include "hud/satellite/skeeto_killstreak_hud.h"
#include "hud/satellite/skeeto_killstreak_hud_externs.h"
#include "hud/satellite/skeeto_netgraph_hud.h"
#include "hud/satellite/skeeto_netgraph_hud_externs.h"
#include "hud/satellite/skeeto_clock_hud.h"
#include "hud/satellite/skeeto_clock_hud_externs.h"
#include "hud/satellite/skeeto_elim_hud.h"
#include "killfeed/skeeto_killfeed_types.h"
#include "killfeed/skeeto_killfeed_mod_externs.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "clientux/system/skeeto_tank_predict_externs.h"
#include "clientux/system/skeeto_throw_land_externs.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "hud/world/skeeto_tank_rock_notice.h"
#include "menu/shell/skeeto_menu_return.h"
#include "shared/skeeto_acid_externs.h"
// Former skeeto_proxy.cpp monolith (green packages baseline).
// Thin skeeto_proxy.cpp only forwards DllMain here.

// skeeto_proxy.cpp — Steam-loaded Skeeto core; legacy entry remains for released users
// Loaded by bin/wininet.dll; reuses recognized native Necola; MSVC event ABI.
// Does NOT MinHook or VMT-hook FireEventClientSide (that fights Necola and crashes on map load).
#ifdef _MSC_VER
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <psapi.h>
#include <shellapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include "hud/ammo/skeeto_overlay_window.h"
#include "hud/ammo/skeeto_overlay_ui.h"
#include "view/skeeto_xhair_window.h"
#include "view/skeeto_xhair_style.h"
#include "view/skeeto_xhair_engine.h"
#include "view/skeeto_xhair_palette.h"
#include "view/skeeto_xhair_surface.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#ifdef _MSC_VER
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "shell32.lib")
#endif
#include <cstdint>
#include <cstddef>
#include <cctype>
#include <cwchar>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include <float.h>
#include <cstdlib>
#include <atomic>
#include <new>
#include "clientux/combat/skeeto_style.h"
#include "platform/skeeto_game_files.h"
#include "platform/skeeto_background.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_owned_cvar.h"
#include "platform/skeeto_cache_offload.h"
#include "hud/satellite/skeeto_elim_persist.h"
#include "settings/skeeto_elim_hud_settings.h"
#include "settings/skeeto_clientux_settings.h"
#include "settings/skeeto_scan_outline_settings.h"
#include "settings/skeeto_listen_local_settings.h"
#include "clientux/listen/skeeto_listen_local.h"
#include "clientux/listen/skeeto_listen_smoker_gate.h"
#include "clientux/listen/skeeto_listen_slots.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
// ListenIsHost() -> skeeto_listen_local_externs.h
#include "clientux/listen/skeeto_listen_director.h"
#include "clientux/listen/skeeto_silent_si.h"
#include "hud/satellite/skeeto_supply_scan_hud.h"
#include "hud/satellite/skeeto_fire_gate_hud.h"
#include "clientux/system/skeeto_catalog_precache.h"
#include "clientux/system/skeeto_sound_volume_runtime.h"
#include "clientux/system/skeeto_crash_guard_runtime.h"
#include "clientux/system/skeeto_reload_progress.h"
#include "clientux/system/skeeto_memprobe_runtime.h"
#include "hud/satellite/skeeto_cache_offload_hud.h"
#include "hud/satellite/skeeto_adren_shove_hud.h"
#include "hud/world/skeeto_finale_rescue_hud.h"
#include "bus/commands/skeeto_skcmd_helpers.h"
#include "bus/commands/skeeto_skcmd_decls.h"
#include "bus/commands/skeeto_kb_list_section.h"
#include "clientux/system/skeeto_cfg_override_impl.h"
#include "clientux/system/skeeto_skt_cvar.h"
#include "clientux/loading/skeeto_fastload_game_pump.h"
#include "clientux/scan/skeeto_alarm_car_glow.h"
#include "view/skeeto_wmodel_scale.h"
#include "bus/skeeto_survivor_glow_bus.h"
#include "clientux/scan/skeeto_clientux_scan.h"
#include "platform/skeeto_career.h"
#include "platform/skeeto_workshop.h"
#include "bus/skeeto_host.h"
#include "bus/commands/skeeto_skcmd_register.h"
#include "bus/skeeto_ui_reload.h"
#include "bus/skeeto_ui_reload_bus_externs.h"
#include "menu/shell/skeeto_menu_input_runtime.h"
#include "menu/shell/skeeto_menu_input_bus_externs.h"
#include "menu/shell/skeeto_menu_discovery_runtime.h"
#include "menu/shell/skeeto_menu_layout.h"
#include "menu/shell/skeeto_menu_paint_engine.h"
#include "clientux/system/skeeto_dsp_lock.h"
#include "settings/skeeto_settings_registry.h"
#include "settings/skeeto_settings_file_read.h"
#include "settings/skeeto_settings_file_save.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "settings/skeeto_overlay_hud_settings.h"
#include "hud/ammo/skeeto_overlay_render.h"
#include "hud/ammo/skeeto_overlay_frame.h"
#include "platform/skeeto_plugins.h"
#include "hud/satellite/skeeto_hud.h"
#include "settings/skeeto_cap_hud_settings.h"
#include "settings/skeeto_team_world_hud_settings.h"
#include "settings/skeeto_ammo_map_hud_settings.h"
#include "settings/skeeto_satellite_hud_settings.h"
#include "settings/skeeto_notice_hud_settings.h"
#include "settings/skeeto_perf_guard_settings.h"
#include "settings/skeeto_client_visual_settings.h"
#include "settings/skeeto_glow_settings.h"
#include "settings/skeeto_hud_gate_settings.h"
#include "settings/skeeto_menu_shell_settings.h"
#include "settings/skeeto_workshop_settings.h"
#include "settings/skeeto_background_settings.h"
#include "settings/skeeto_cfg_override_settings.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
// hit_feedback_settings owns persisted style/settings; bus still owns live combat paint hooks via skeeto_hit_feedback_externs.
#include "clientux/combat/skeeto_hit_feedback_externs.h"
#include "settings/skeeto_navigation_settings.h"
#include "settings/skeeto_hit_feedback_settings.h"
#include "clientux/combat/skeeto_hit_feedback_runtime_externs.h"
#include "clientux/combat/skeeto_hit_feedback.h"
#include "clientux/combat/skeeto_si_health.h"

#include "menu/shell/skeeto_menu_page.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "platform/skeeto_background_externs.h"
#include "settings/skeeto_escmenu_settings.h"
#include "clientux/system/skeeto_cfg_override_externs.h"
#include "shared/skeeto_perf_guard_externs.h"
#include "hud/satellite/skeeto_satellite_hud_externs.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "clientux/combat/skeeto_damage_events.h"
#include "clientux/combat/skeeto_damage_events_queue.h"
#include "clientux/system/skeeto_game_events.h"
#include "clientux/system/skeeto_game_events_shared.h"
#include "clientux/system/skeeto_local_play.h"
#include "clientux/system/skeeto_bot_names.h"
#include "clientux/system/skeeto_netvars.h"
#include "hud/satellite/skeeto_haz_hud.h"
#include "view/skeeto_xhair_runtime.h"
#include "clientux/system/skeeto_spotlight.h"
#include "navigation/skeeto_navigation.h"
#include "skeeto_version.generated.h"
#include "shared/skeeto_ui_text.h"
#include "view/skeeto_freecam.h"
#include "shared/skeeto_local_draw_gate.h"
#include "view/skeeto_fpb.h"
#include "view/skeeto_fpb_dynamic.h"
#include "view/skeeto_fpb_viewcompat.h"
#include "ui_main/skeeto_mainui_services.h"
#include "ui_main/skeeto_mainui_dispatch.h"
#include "ui_main/skeeto_mainui_battle_capture.h"
#include "ui_main/skeeto_mainui_editor.h"
#include "ui_main/skeeto_mainui_editor_host.h"
#include "shared/skeeto_tex_xhair.h"
#include "shared/skeeto_tex_xhair_externs.h"
#include "ui_esc/skeeto_escui_editor.h"
#include "ui_esc/skeeto_escui_platform.h"
#include <ShlObj.h>
#include "shared/skeeto_bootstrap_runtime.h"
#include "shared/skeeto_bootstrap_common.h"
#include "shared/skeeto_filesystem.h"
// Pure viewmodel math/profile storage. Rebuild only on edit/load; Apply does fixed
// matrix arithmetic, with no allocation, engine call, IO, or per-field probing.
#include "view/skeeto_skviewmodel.h"
#include "settings/skeeto_viewmodel_settings.h"
#include "view/skeeto_viewmodel_io.h"
#include "view/skeeto_viewmodel_runtime.h"
bool g_uiAutoEnglish = false;
bool g_uiLanguageReady = false;
bool CmdLineHasFlag(const char* flag);
int g_optCrashGuardCacheMb = 0;
int g_optCrashGuardIndexCount = 0;
bool g_optCacheOffload = false;
bool g_cacheOffloadLaunch = false;


std::atomic_bool g_cacheOffloadReportRequested{false};


// g_uiLang -> skeeto_menu_shell_settings.*
void MenuShellLanguagePublish();

using CreateInterfaceFn = void* (*)(const char*, int*);
using DispatchParticleFn = void(__cdecl*)(const char*, float*, float*, int, int, int);
using PrecacheParticleFn = int(__cdecl*)(const char*);
using ParticleManifestFn = void(__cdecl*)(void*);
using ParticleManifestFileFn = void(__cdecl*)(void*, const char*);
using AddListenerFn = bool(__thiscall*)(void*, void*, const char*, bool);
using RemoveListenerFn = void(__thiscall*)(void*, void*);
using ClientCmdFn = void(__thiscall*)(void*, const char*);
using FindCmdBaseFn = void*(__thiscall*)(void*, const char*);
using RemoveFlagsFn = void(__thiscall*)(void*, int);
using AddFlagsFn = void(__thiscall*)(void*, int);
using GetFlagsFn = int(__thiscall*)(void*);

#include "shared/skeeto_fcvar_bits.h"

int CountPat(const char* module, const char* pattern, uintptr_t* out, int maxOut);
bool BackgroundPtrInModule(const void* p, HMODULE mod);

std::atomic_bool g_ready{false};
// Worker loop flag — cleared on process/DLL detach so we stop touching engine APIs during quit.
std::atomic_bool g_run{true};
// One process-lifetime stop event, created before installing any client hooks.
// Only UI/input threads wait on it; no engine calls, polling or per-frame work.
HANDLE g_clientUiStopEvent = nullptr;
std::atomic<unsigned> g_clientUiWaitFaults{0};
// Paint thread id (set on first EngineVGui::Paint). Worker must not call engine APIs after this.
DWORD g_paintTid = 0;
// One EngineVGui::Paint can ask ISurface for the same dimensions from many HUD
// modules. Cache only inside that Paint call; calls outside Paint remain direct.
// Last Skeeto subsystem before a crash (sticky). 0=idle.
enum : int {
	kBcIdle = 0, kBcPaint, kBcEvent, kBcHit, kBcLevelInit, kBcXhair, kBcWorker, kBcSettings, kBcMenu
};
static std::atomic<int> g_crashBc{kBcIdle};
void CrashMark(int bc) { g_crashBc.store(bc, std::memory_order_relaxed); }
DispatchParticleFn g_dispatch = nullptr;
PrecacheParticleFn g_precache = nullptr;
// Optional extension of the engine particle manifest. The detour is
// deliberately absent unless it was enabled before process startup.
static ParticleManifestFn g_origSkeetoParticleManifest = nullptr;
static ParticleManifestFileFn g_loadSkeetoParticleManifestFile = nullptr;
static uint8_t* g_skeetoParticleManifestTarget = nullptr;
static uint8_t* g_skeetoParticleManifestTrampoline = nullptr;
static uint8_t* g_skeetoParticleManifestChainTarget = nullptr;
static uint8_t g_skeetoParticleManifestOriginal[6]{};
static bool g_skeetoParticleManifestHookInstalled = false;
static bool g_skeetoParticleManifestInstallRefused = false;
static bool g_skeetoParticleManifestBootEnabled = false;
static bool g_skeetoParticleManifestInjected = false;
void* g_engine = nullptr;
void* g_events = nullptr;
void* g_entlist = nullptr;
void* g_trace = nullptr; // EngineTraceClient003 — CI gun hit TraceRay
void* g_engineSound = nullptr; // IEngineSoundClient003
void* g_cvar = nullptr;
// g_surf → skeeto_surf_helpers.cpp
DWORD g_localAirHitAt[65]{}; // local hit while Hunter was in its airborne attack state
#include "clientux/system/skeeto_netvars_bus_externs.h"
#include "bus/commands/skeeto_skcmd_mainmenu_bus_externs.h"
#include "clientux/system/skeeto_game_events_bus_externs.h"
// Checkpoint kill ledger: [0]=CI [1..6]=SI [7]=Witch [8]=Tank (Danyria/community).
int g_hitDetectLogLeft = 80;

static FILE* g_log = nullptr;
HMODULE g_self = nullptr;
int g_deathLogLeft = 80;
int g_evtLogLeft = 80;
int g_skipLogLeft = 40;
volatile LONG g_fireCalls = 0;
float g_fxOrigin[3]{};
float g_fxAngles[3]{0.f, 270.f, 0.f};
bool g_listening = false;
void* g_listenerManagerAtRegistration = nullptr;
static bool g_mapRoundStartSeen = false;
// Chapter edges are observed by the Sleep worker through Paint-owned atomics.
// The worker may only request a refresh; GAMEEVENTSMANAGER and recv-side state
// are touched later by EngineVGui::Paint on the game thread.
std::atomic_bool g_mapEnterGameThreadResetPending{false};
static std::atomic<DWORD> g_levelInitResetRequestedAt{0};
// LevelInit/round_start arm one game-thread cleanup. Engine loading state,
// rather than an arbitrary elapsed time, decides when it can run.
std::atomic_bool g_mapEnterCvarReapplyPending{false};
// Mirrors the post-mission transition state for readers outside Paint. No
// elapsed-time HUD gate: LevelInit/round_start clears it immediately.
std::atomic_bool g_hudTransitionQuiet{false};
int g_localUserId = -1;
// Overlay clear delay (ms). Particles use PCF lifetime; r_screenoverlay has none — we clear manually.
// JSON may override per-event via optional overlay_ms (0 / omitted = these defaults).

 // hit marks feel sticky if too long


// Events only request the cleanup; the engine command runs later on Paint.

// Local survivor checkpoint damage totals (server-attributed). Paint samples deltas.
// Last Witch entity for checkpoint dmg display. Never full-scan the entlist on Paint.
int g_feedbackLogLeft = 60;
// Common-hit (bullet_impact TraceRay) must not stomp kill/headshot sounds/overlays.
// Stamp from FireGameEvent; MASK_SHOT TraceRay + hit FX run on EngineVGui::Paint
// (not FireGameEvent, not FSN, not the Sleep worker — all three nested under or
// raced L4N's datacache walk; see reference/datacache崩溃排查.md).
DWORD g_lastLocalUidRefreshAt = 0;
// HP attribution uses a short melee/chainsaw attack window or a local gun impact.
// These are client-side estimates: the health netvar contains no attacker ID.
std::atomic<DWORD> g_meleeAttackUntil{0};
std::atomic<DWORD> g_lastLocalGunImpactAt{0};
// g_feedbackStreakWindowSec -> skeeto_hit_feedback_settings.*

bool g_reachAnimSuppress = false;
DWORD g_reachAnimHoldUntil = 0;
int g_reachLogLeft = 64;

using LevelInitPreFn = void(__fastcall*)(void*, void*, const char*);
using ServerLevelInitFn = bool(__fastcall*)(void*, void*, const char*, const char*, const char*, const char*, bool, bool);
using ServerLevelShutdownFn = void(__fastcall*)(void*, void*);
using EnginePaintFn = void(__fastcall*)(void*, void*, int);
void* g_baseClient = nullptr;
void* g_engineVgui = nullptr;
void* HudVguiPaintInterface() { return g_engineVgui; }
LevelInitPreFn g_origLevelInitPre = nullptr;
static void* g_hookLevelInitPre = nullptr;
static bool g_levelInitHookLogged = false;
ServerLevelInitFn g_origServerLevelInit = nullptr;
ServerLevelShutdownFn g_origServerLevelShutdown = nullptr;
void* g_hookServerLevelInit = nullptr;
void* g_hookServerLevelShutdown = nullptr;
bool g_serverLevelHookLogged = false;
void EnsureServerGameHooks();
static EnginePaintFn g_origEnginePaint = nullptr;
static void* g_hookEnginePaint = nullptr;
static bool g_enginePaintHookLogged = false;
static bool g_backgroundEarlyPaintHooked = false;
// The startup background bridge may be wrapped by Necola before the rest of
// Skeeto is ready. Keep its downstream target immutable and promote the same
// hook in place; replacing the VMT entry later can otherwise create
// Necola -> early bridge -> Necola recursion depending on startup order.
static EnginePaintFn g_backgroundEarlyOrigPaint = nullptr;
static std::atomic_bool g_enginePaintFullReady{ false };
static constexpr int kVmtEngineVGuiPaint = 14;
static constexpr int kPaintInGamePanels = (1 << 1);



static void PumpBoundaryOverlayClear();

void XhairTick();

void XhairHideNow();



bool LocalEyePos(float* outEye);
HWND FindGameWindow();
static bool HwndIsGameOwned(HWND w);
static void HwndClassShort(HWND w, char* out, int cap);
static bool InputFocusSample(HWND* fg, HWND* focus, HWND* cap);
static void InputFocusTick();
static void EnsureClientLevelHooks();
static bool InstallBackgroundEarlyPaintHook();
static void InstallSkeetoParticleManifestHook();
static bool BackgroundCoreWanted();
void ClampUpgradeAmmoHud();
void MainUiHubParameterized(int action,const char* parameter);
std::atomic_bool g_mainUiBackgroundOnly{false}; // Temporary display mode; never persisted.
bool g_mainUiQuitting=false; // Paint-owned exit presentation.
bool g_mainUiBackgroundEsc=false;
std::atomic_bool g_mainUiUnderlay{false}; // Background lifecycle may read this owner.
bool VictimWasAirborne(int ve, bool jockey);
void TankSpawnNoticeClear();
void TankRockNoticeClear();
void TankRockNoticeClearUser(int userId);
void TankRockNoticeOnAbilityUse(void* ev);

void SurvivorGlowConfigChanged();


void AdrenHudOnLocalUsed();



void HazHudOnThrow(int kind, const float* land, float flightSec);
bool HazHudThrowNotifyWanted();
void HazHudClearZones();

void HudPostMissionQuietBegin(const char* why);
static void HudPostMissionQuietClear(const char* why);
void HudMapEnterStableArm(const char* why);


static void BackgroundPaintBeforeOriginal(int mode);
static void BackgroundPaintAfterOriginal();
static void BackgroundRestoreOriginal();
static void BackgroundClearHoldPlaceholder();
static void BackgroundResetHoldBudget();
void BackgroundApplyConfig();
void BackgroundSyncVolumeFromConVar();

void AudioMixerPushConVars();
static void PumpSkeetoOwnedConVars();
int ConVarReadIntBounded(void* var, int lo, int hi);
bool CvarPokeFloatValue(void* var, float v);



static void ClientUxBackItemsPump();




void ConEcho(const char* s);
static void RegisterSkeetoCvarCommands();

std::atomic<unsigned> g_campaignMapEpoch{1};
std::atomic_bool g_campaignRoundReset{false};
static void ClientUxApplyMapStableCvars();
void HudRefreshResolutionScale();




bool g_emitSoundOk = true; // IEngineSound::EmitSound (atten) usable
int g_emitSoundIdx = 5;    // first EmitSound overload (L4D2 hl2sdk)

// =============================================================================
// Menu: IEngineVGui::Paint + ISurface (engine HUD draw). No Win32 menu HWND.
// Digits: Paint GetAsyncKeyState for UI; IN_KeyEvent chained once (Necola-style)
// eats 0–9/Esc/... while menu open so binds (slot*) do not fire. No heal loop.
// No SaveSettings/ClientCmd inside the detour. No slot1–10 ConCommand wrap.
// =============================================================================
// g_optSound -> skeeto_menu_shell_settings.*
// Debug log to game-root skeeto.log. Missing ini key = off (old and new users).
// g_optDebugLog -> skeeto_menu_shell_settings.*
bool g_debugLogLaunch = false; // -skeeto_debug only affects this process; never saved to ini.
bool DebugLogWanted() { return g_optDebugLog || g_debugLogLaunch; }
// Independent feedback SFX volume (0–100). Multiplies EmitAmbientSound only —
// does NOT touch engine volume / snd_musicvolume.
int g_optSfxVol = 100;
// g_optIcon / hit_mode / style channels -> skeeto_hit_feedback_settings.*
// g_optBossHitActiveOnly → skeeto_clientux_settings.*
bool g_optKillFx = false;
// skeeto_particle_* -> skeeto_hit_feedback_settings.*
// -1: no valid command-line override; 0/1: force this process only.
// The saved menu setting remains independent and is never rewritten here.
static int g_skeetoParticlePlatformCmdOverride = -1;

static bool SkeetoParticlePlatformEffectiveEnabled() {
	return g_skeetoParticlePlatformCmdOverride >= 0
		? g_skeetoParticlePlatformCmdOverride != 0
		: g_optSkeetoParticlePlatform;
}

bool HitModeCiAllowed() { return g_optHitMode == 2; }
bool HitModeSiAllowed() { return g_optHitMode != 0; }
// Any feature that needs local gun/melee attribution via HP proxy or impact stamp.
bool NeedGunHitAttribution() {
	return HitModeSiAllowed() || HitModeCiAllowed() || WorldNoticeAirborneTrackingWanted() || CfXhairWanted() || CfFeedbackWanted();
}
static bool NeedHealthProxyWork() {
	return HitModeSiAllowed() || WorldNoticeAirborneTrackingWanted();
}
// Menu page IDs: single source menu/shell/skeeto_menu_pages.h
int g_menuPage = 0;
int g_menuPagePrev = -1;
int g_menuSub = 0;          // 当前页的子页索引（>9 项的页才用；每页序号从 1 起）
bool g_menuVisible = false;
bool g_menuParked = false;
// Whether the physical `[` key is reserved for opening the Skeeto menu.
// Declared near menu input code so both Paint polling and IN_KeyEvent gating
// use the exact same switch.
// g_optForceMenuBind -> skeeto_menu_shell_settings.*
// When force-bind is disabled, a user may still bind `[` to skeeto_menu. The
// normal engine command path handles that binding; this timestamp is only a
// deferred fallback for builds where IN_KeyEvent reports the binding but the
// command callback is skipped by another input hook.
std::atomic<DWORD> g_menuBracketPendingAt{ 0 };

bool HudMenuPage(int page) {
	return g_menuVisible && !g_menuParked && g_menuPage == page;
}

bool LastMusicMenuActive() { return HudMenuPage(kMenuPageLastMusic); }

// HUD position-preview rules (keep when adding new screen HUDs):
// 1) Own settings page: always draw with demo rows (HudMenuPage), even if the
//    option is currently off — so users can place it before enabling.
// 2) Peer layout preview: while ANY HudLayoutSubPage is open, every ENABLED
//    HUD in that list also draws (HudWantsDraw + opt). Those peers must fill
//    demo/fake rows via HudLayoutPeer(...), otherwise an empty live buffer
//    makes the panel invisible during position nudges.
// 3) Large panels (TAB 80/82, chapter stats 81/83/94/95) stay OUT of
//    HudLayoutSubPage so they do not auto-stack when adjusting other HUDs;
//    they only preview on their own pages (or held-key live view).
// 4) Chapter score toast HUD (93) is in the list; when that page is open the
//    Paint path may draw the big chapter/TAB panel underneath first.
bool HudLayoutSubPage() {
	if (!g_menuVisible || g_menuParked) return false;
	switch (g_menuPage) {
	case kMenuPageCacheOffload: return g_optCacheOffload;
	case kMenuPageRouteProgressHud: return true;
	case 5: case 12: case 13: case 14: case 15: case 17: case kMenuPageSiWarningHud:
	case 21: case 22: case 23: case 24: case 27: case 28: case 29: case 30: case 32: case 33: case 36: case 39: case 40: case 41: case kMenuPageMemoryHud: case kMenuPageBossPresenceHud: case kMenuPageSiPresenceHud: case kMenuPageWitchStartleHud: case kMenuPageTankRockNotice: case kMenuPageVoiceHud: case kMenuPageAmmoGfxHud: case kMenuPageAmmoSegHud: case kMenuPageBwSelfHud: case kMenuPageClientDmgNum: case kMenuPageDamageKillHud: case kMenuPageUpgradeAmmoHud: case kMenuPageKillFeed: case kMenuPageMateLast: case kMenuPageMateLow: case kMenuPageMateSave: case kMenuPageInteractHud: case kMenuPageTongueCutHud: case kMenuPageChapStatsScoreHud: case kMenuPageTankTargetHud: case kMenuPageDamageSourceHud: case kMenuPageFriendlyFireHud: case kMenuPageSiAggroHud: case kMenuPageWitchRageHud: case kMenuPageBossDmgBoardHud: case kMenuPageIgniteHud: case kMenuPageWitchHpHud: 	case kMenuPageLaserRoundNotice:
	case kMenuPageLocalDirector:
	case kMenuPageSupplyScanHud:
		return true;
	default: return false;
	}
}

bool HudWantsDraw(bool opt, int page) {
	if (HudMenuPage(page)) return true;
	if (HudLayoutSubPage() && opt) return true;
	return opt;
}

bool HudLayoutPeer(bool opt, int page) {
	return HudLayoutSubPage() && opt && !HudMenuPage(page);
}

bool SkeetoFeaturesOn();
bool IdleSwapHudQuietActive();

HWND g_gameHwnd = nullptr;
static DWORD g_menuLastDrawAt = 0;
static bool g_menuPaintDirty = false;
HFONT g_menuGdiFont = nullptr;
int g_menuGdiFontTall = 0;
int g_menuGdiR = 255, g_menuGdiG = 255, g_menuGdiB = 255;
static bool g_dbgNecolaOrig = false;
static HMODULE g_necolaRuntime = nullptr;
// g_optNecolaAutoload → skeeto_listen_local_settings.*
static int g_necolaCmdOverride = -1; // -skeeto_necola 0/1 for this launch; -1 absent, -2 invalid
std::atomic<int> g_dbgLocalEnt{ 0 };
std::atomic<int> g_dbgLifeState{ -1 };
std::atomic<int> g_dbgLocalTeam{ -1 };
std::atomic<int> g_dbgObsMode{ -1 };
static std::atomic<int> g_dbgIncap{ -1 };
// Post-mission / transition: skip TeamHud + entity HUD that hit vgui surface hard while stats UI is up.
bool g_hudPostMissionQuiet = false;
int g_hudMatCreatesThisPaint = 0;
int g_hudMatCreateTotal = 0; // lifetime CreateNewTextureID (TeamHud / SurfHudMat)
bool g_hudMatTouchedThisPaint = false;
unsigned int g_surfTextureDrawFaults = 0;
unsigned int g_surfTextureQueryFaults = 0;
unsigned int g_surfTextureCreateFaults = 0;
int g_hudMatInvalidations = 0;
unsigned int g_texXhairInvalidations = 0;
std::atomic<DWORD> g_renderProbeUntil{0};
unsigned int g_renderProbeFrames = 0;
unsigned int g_renderProbeSlowFrames = 0;
unsigned long long g_renderProbeMaxTotalUs = 0;
unsigned long long g_renderProbeMaxOrigUs = 0;
unsigned long long g_renderProbeMaxSkeetoUs = 0;
LONGLONG g_renderProbeQpcFreq = 0;
static constexpr int kHudMatCreateBudgetPerPaint = 2;
static constexpr int kHudMatCreateLifeMax = 64; // faces+sheets+few icon_* only; was unbounded
static constexpr unsigned int kHudMatSoftInvalidationLifeMax = 8;
std::atomic<bool> g_paintInGame{ false };
std::atomic<bool> g_paintConnected{ false };
std::atomic<bool> g_paintLoading{ false };
std::atomic<bool> g_paintGameUiVisible{ false };
static DWORD g_focusLeftAt = 0;
std::atomic_bool g_xhairHideScene{ false }; // set on game thread only
DWORD g_xhairHideUntil = 0;
static bool g_sawGameWindow = false;
void MenuForceClose();
static void IdleSwapHudClearQuiet();
// Idle-flashlight module (client QoL). Defined far below; menu + Paint call in early.

void SurfEnsureHudSubFont();
static void* EngNetChan();
void MenuShellApplyLayeredAlpha();
void MenuMarkDirty() { g_menuPaintDirty = true; }

void EscUiScheduleSettingsSave() {
    RequestDeferredSettingsSave(GetTickCount() + 400u);
    MenuMarkDirty();
}
// Design size (logical). Scale fit uses this reference; painted panel height is content-driven.
int g_menuW = kMenuDesignW;
int g_menuH = kMenuDesignH;
float g_menuScale = 1.f;
int g_menuFrameDesignH = kMenuDesignH; // this frame's panel height in design units
int g_menuFrameDesignW = kMenuDesignW; // this frame's panel width in design units
int g_menuClientCw = 0;
int g_menuClientCh = 0;
bool g_menuLayoutDry = false;
int g_menuContentBottom = 0;
int g_menuContentRight = 0;

// In-game menu layout / style -> skeeto_menu_shell_settings.*
// Kill-count HUD runtime (settings → skeeto_elim_hud_settings.*; persist → skeeto_elim_persist.*).
char g_elimLastMap[64] = {};
bool g_optHideAllCustomHud = false; // master visibility gate; vanilla HUD hiding stays independent
bool g_optHideAllWorldHud = false;  // master visibility gate; child switches remain unchanged
// Diagnostic pause: custom/world HUD drawing and their data sampling stop; menu, crosshair and
// driver modules stay. Edge actions live in PauseSamplingEdgePump (Paint thread).
bool g_optPauseSampling = false;
int g_hudResolutionScalePct = 100;
int g_hudResolutionScaleRawPct = 100; // always refreshed; panels may opt in without master
static constexpr int kElimFontStep = kHudFontStep;
// Local melee_kill stamp: cheaper/reliable melee-kill flag for death paths.
DWORD g_meleeKillAt = 0;
int g_meleeKillUid = 0;
int g_meleeKillEnt = 0;
// Witch death: infected_death miscounts as CI; witch_killed undoes the same attacker.
GameEventsCiKillUndo g_ciKillUndo{};
ElimTankDedupSlot g_elimTankDedup[4]{}; // overlapping multi-Tank deaths need more than one uid
DWORD g_elimTankUnmatchedAt[2][4]{};    // id-less player_death / tank_killed pairing
// Client UX auto datacache clear; pump and HUD runtime in skeeto_memory_hud.cpp
bool g_optClientAutoClearDatacache = false;
// Active SI counters. Only enabled metrics trigger a bounded 1..32 player-slot
// sample once per second; no general entity-table traversal is used.

// Extra HUD: speed / round timer settings → skeeto_elim_hud_settings.*.
// Workshop auto-update (ZIP disguised as .vpk under addons/workshop/). Default on.
bool g_optWorkshopUpdate = true;
// Steam published file id — only probe addons\workshop\<id>.vpk (no folder scan).
char g_workshopId[24] = "3787239937";
bool g_optMapHud = false;
bool g_optSupplyRadar = false;
int g_mapHudAlign = 4;
bool g_mapHudAbs = false;
int g_mapHudOffX = 0;
int g_mapHudOffY = 8;
int g_mapHudFont = 22;
int g_mapHudScale = 100;
int g_mapHudLayoutFont = 22;
unsigned long g_mapHudFontId = 0;
int g_mapHudFontTall = 0;
unsigned long g_mapHudFontSmId = 0;
int g_mapHudFontSmTall = 0;
bool g_optReviveHud = false;
bool g_optInteractHud = false;   // screen HUD: local player's own interaction progress
bool g_optTankTargetHud = false; // client-side Tank m_lookatPlayer target HUD
bool g_optDamageSourceHud = false;
bool g_optFriendlyFireHud = false;
bool g_optSiAggroHud = false;      // SI m_lookatPlayer == local player
bool g_optWitchRageHud = false;    // Witch m_rage / m_wanderRage
bool g_optWitchHpHud = false;      // Witch checkpoint damage estimate HUD
bool g_optBossDmgBoardHud = false; // post tank_killed / witch_killed damage ranking
bool g_optIgniteHud = false;       // zombie_ignited on Witch / Tank toast
int g_damageSourceHudMode = 0; // 0=teammates, 1=all sources
bool g_optWorldFriendlyFireDmgNum = false;
int g_revHudAlign = 4;
bool g_optInteractHudAbs = false;
int g_optInteractHudAlign = 4;
int g_interactHudOffX = 0;
int g_interactHudOffY = 168;
int g_interactHudFont = 14;
int g_interactHudScale = 100;
bool g_revHudAbs = false;
int g_revHudOffX = 0;
int g_revHudOffY = 168;
int g_revHudFont = 20;
int g_revHudScale = 100;
int g_revHudLayoutFont = 20;
unsigned long g_revHudFontId = 0;
int g_revHudFontTall = 0;
unsigned long g_revHudFontSmId = 0;
int g_revHudFontSmTall = 0;
// Adrenaline duration HUD — ampule + ECG (not glass-stripe panels).
bool g_optAdrenHud = false;
int g_adrenHudAlign = 5;
bool g_adrenHudAbs = false;
int g_adrenHudOffX = 0;
int g_adrenHudOffY = 140;
int g_adrenHudFont = 28;
int g_adrenHudScale = 100;
int g_adrenHudLayoutFont = 28;
// Shove fatigue / cooldown HUD — punch dial (not glass / not adren ampule).
bool g_optShoveHud = false;
int g_shoveHudAlign = 5;
bool g_shoveHudAbs = false;
int g_shoveHudOffX = 0;
int g_shoveHudOffY = 220;
int g_shoveHudFont = 18;
int g_shoveHudScale = 100;
int g_shoveHudLayoutFont = 18;
// Reload / next-fire radial near crosshair — twin arc gate.
bool g_optFireGateHud = false;
bool g_fireGateHudReload=true,g_fireGateHudFire=true;
bool g_fireGateHudAbs = false;
int g_fireGateHudOffX = 0; // from screen center
int g_fireGateHudOffY = 0;
int g_fireGateHudSize = 56; // radius px at 1080p-ish; clamped
int g_fireGateHudSide = 0; // 0下 1上 2左 3右 — arc opens away from crosshair
bool g_reloadOverlaySuppressXhair = false; // Paint thread, refreshed before every crosshair dispatch
// Hazard tags — ground molotov / bile jar / Spitter acid duration.
bool g_optHazMolotov = false;
bool g_optHazBileJar = false;
bool g_optHazSpitter = false;
int g_hazHudAlign = 3;
bool g_hazHudAbs = false;
int g_hazHudOffX = 0;
int g_hazHudOffY = 300;
int g_hazHudFont = 16;
int g_hazHudScale = 100;
int g_hazHudLayoutFont = 16;
bool g_optTeamHud = false;
int g_teamWorldNamesColor = RGB(210, 235, 255);
int g_teamWorldNamesSize = 14;
unsigned long g_teamWorldNamesFont = 0;
int g_teamWorldNamesFontPx = 0;
bool g_optNativeWorldNames = false; // stock style, bounded team cache, realism disabled
bool g_optTeamWorldNames = false; // independent survivor nameplates, disabled in realism
bool g_optTeamWorldHud = false; // compact always-on HP tag above remote survivors
bool g_optWorldFriendlyFire = false;
bool g_optWorldWitchKill = false;
bool g_optWorldTankKill = false;
bool g_optWorldRescue = false;
bool g_optWorldMeleeSkeet = false;
bool g_optWorldLevel = false;
bool g_optWorldSkeet = false;
bool g_optWorldTongueCut = false;
bool g_optWorldMeleeCrown = false;
bool g_optWorldCrown = false;
bool g_optWorldActionProgress = false;
bool g_optWorldBileMark = false;
bool g_optWorldTankSlayer = false;
bool g_optWorldWitchStartle = false;
bool g_optWorldBlackWhite = false;  // teammate black-and-white badge above their world bar
bool g_worldHudRealism = false;
// Per-character survivor outline color. -1 means server/game default (no override).
// Character order matches Team HUD: Nick, Rochelle, Coach, Ellis, Bill, Zoey, Francis, Louis.
int g_survivorGlowSel = 0;
#include "shared/skeeto_client_perf_types.h"
// -1 means the game/other mods retain ownership of the corresponding RGB Cvars.
int g_glowStateColor[kGlowStateCvarCount] = { -1, -1, -1, -1, -1 };
int g_glowStateSel = 0;
SurvivorGetGlowColorFn g_origSurvivorGetGlowColor = nullptr;
void** g_survivorGlowVtable = nullptr;
DWORD g_chargerChargeUntil[65]{}; // event-driven Level window; no entity polling
int g_teamHudFont = 22;
int g_teamHudSel = kTeamHudSelSelf; // 默认先挪自己的固定血条
int g_teamHudStyle = 0; // 0经典 1竞技条 2极简 3战术格 4大数字 5角色色 6切角框
int g_teamHudScale = 100;
int g_teamHudShow = kTeamHudShowAll; // 0全队 1仅自己
int g_teamHudMaxOthers = kTeamHudCardMax; // 1..kTeamHudCardMax teammate cards when not self-only
int g_teamHudPxOverride = 0; // paint-only scale (self card); avoids mutating g_teamHudScale mid-frame
int g_teamHudX[kTeamHudCardMax] = { 16, 16, 16, 16, 392, 392, 392, 392 };
int g_teamHudY[kTeamHudCardMax] = { 16, 124, 232, 340, 16, 124, 232, 340 };
// 自己的血条：与角色栏位脱钩，位置固定，不随本局角色变化
bool g_dirHudAbs = false;
int g_dirHudX = 0;
int g_dirHudY = 14;
int g_dirHudScale = 100;
int g_dirHudFont = 24;
int g_dirHudLayoutFont = 24;
bool g_optAmmoHud = false;
bool g_optAmmoHudClipOnly = false;
bool g_optAmmoHudSecClip = false; // show secondary (pistol/magnum/saw) magazine
int g_ammoGfxStyle = 0;     // 0 off / 1 segments / 3 straight bar; 2 is retired
int g_ammoGfxPos = 3;       // bar: 0 up / 1 down / 2 left / 3 right; default right
int g_ammoGfxScale = 100;   // 50-200 shared
bool g_ammoSegAbs = false;  // segment free XY
int g_ammoSegOffX = 0;
int g_ammoSegOffY = 0;
bool g_ammoHudAbs = false;
int g_ammoHudOffX = 0;
int g_ammoHudOffY = 0;
int g_ammoHudFont = 36;
int g_ammoHudScale = 100;
int g_ammoHudLayoutFont = 36;
bool g_optUpgradeAmmoHud = false;
bool g_upgradeAmmoHudAbs = false;
int g_upgradeAmmoHudAlign = 4;
int g_upgradeAmmoHudOffX = 0;
int g_upgradeAmmoHudOffY = 0;
int g_upgradeAmmoHudScale = 100;
bool g_optBwSelfHud = false;
bool g_bwSelfHudAbs = false;
int g_bwSelfHudAlign = 4;
int g_bwSelfHudOffX = 0;
int g_bwSelfHudOffY = 0;
int g_bwSelfHudScale = 100;
bool g_optItemHud = false;
int g_itemHudAlign = 4;
bool g_itemHudAbs = false;
int g_itemHudOffX = 150;
int g_itemHudOffY = 90;
int g_itemHudScale = 100;
int g_itemHudNade = 0;
int g_itemHudKit = 0;
int g_itemHudPills = 0;
DWORD g_itemHudSampleAt = 0;
// local_* INI / necola_autoload → skeeto_listen_local_settings.*
// Listen-host only: post-hook StartMeleeSwing so cooldown follows scripts/melee
// stock primary cooldown limits. Default off; remote untouched.
// Dedicated-like: keep normal playback rate; allow the next swing to interrupt mid-anim.
// local_melee_script_timing / local_pausable → skeeto_listen_local_settings.*
// local_director_* / local_debug_* → skeeto_listen_local_settings.*
bool g_localDebugHitboxesApplied = false;
// Client UX (works on listen + remote; pure client draw).
// Client-only survivor BOT display names. Empty entries follow the effective
// game/mod localization. No network player name or server state is changed.
const BotNameDef kBotNameDefs[kBotNameCount] = {
	{ "nick",     L"Nick",     "L4D360UI_Gambler" },
	{ "rochelle", L"Rochelle", "L4D360UI_Producer" },
	{ "coach",    L"Coach",    "L4D360UI_Coach" },
	{ "ellis",    L"Ellis",    "L4D360UI_Mechanic" },
	{ "bill",     L"Bill",     "L4D360UI_NamVet" },
	{ "zoey",     L"Zoey",     "L4D360UI_TeenGirl" },
	{ "francis",  L"Francis",  "L4D360UI_Biker" },
	{ "louis",    L"Louis",    "L4D360UI_Manager" },
};
bool g_optClientBotNames = false;
wchar_t g_clientBotNames[kBotNameCount][kBotNameMaxUnits + 1]{};
char g_clientBotNamesUtf8[kBotNameCount][96]{};
int g_botNameMenuRole = 0;
wchar_t g_botNameMenuStatus[128]{};
bool g_optClientThrowLand = false;    // throwable landing marker
bool g_throwLandOnAttack = true;     // preview only while holding LMB by default
int g_throwLandStyle = kThrowStyleBeam;
int g_throwLandHz = 0; // 0 keeps the existing adaptive 20 Hz / 150 ms cadence
static constexpr int kThrowRefreshRates[] = { 0, 10, 20, 30, 60 };
std::atomic_bool g_throwLandReset{false};
// Paint is the only producer. Explicit render diagnostics may read on the game
// thread; timing is collected only while the existing render probe is enabled.
ThrowPredictDiag g_throwPredictDiag{};
bool g_optStaggerHud = false;         // local-interaction SI stagger window (single world target)
int g_staggerHudStyle = 0;            // 0=yellow vertical strip (side), 1=hourglass above head
bool g_optWorldTankPredict = false;   // world HUD: Tank punch timer / facing / range / look-at
bool g_optWorldTankPredictTimer = true;
bool g_optWorldTankPredictFacing = true;
bool g_optWorldTankPredictRange = true;
bool g_optWorldTankPredictTarget = true;
bool g_optClientNoCorpseSi = false;   // zero SI/Tank ragdoll cvars; never hide pawn slots
// client_hide_back_* settings → skeeto_clientux_settings.* (menu table in skeeto_platform_menu.h)
static constexpr int kClientAddonBitsOffset = 0x1880;
static constexpr int kClientAddonWeaponsOffset = 0x1884;
using ClientAddonUpdateFn = void(__thiscall*)(void*);
static ClientAddonUpdateFn g_origClientAddonUpdate = nullptr;
static uint8_t* g_clientAddonTarget = nullptr;
static uint8_t g_clientAddonPatch[6]{};
bool g_clientAddonHooked = false;
bool g_clientAddonFailed = false;
uint32_t g_clientAddonCalls = 0, g_clientAddonFiltered = 0;
std::atomic_uint32_t g_clientAddonWrongThread{0};
bool g_optClientNoCorpseCi = false;   // zombie_death exact CI/Witch hide + maxcount cvars
bool g_optClientCorpseDissolve = false;   // SI/Tank particle dissolve (remote OK)
bool g_optClientCorpseDissolveCi = false; // Common + Witch particle dissolve (remote OK)
// Periodic cl_destroy_ragdolls. Standalone OK; also compatible with dissolve (unlike no-corpse
// cvar zeroing, does not fight particle parenting).
bool g_optClientDissolveRagClean = false;
DWORD g_dissRagCleanNextAt = 0;
// kDissRagCleanIntervalMs — see skeeto_render_effects.h
int g_optClientDissolveType = 2;        // 0 Normal / 1 Electrical / 2 Electrical Light / 3 Core
int g_optClientDissolveMs = 550;        // effect lifetime + timing scale basis
// campaign_*_outline* / interact_scan_* / client_alarm_car_glow_* → skeeto_scan_outline_settings.*
int g_interactScanSel = 0;
bool g_optClientPerf[kClientPerfGroupCount] = {}; // SkeetoScript Client Perf Presets; all default off
bool g_clientPerfDirty = false;
bool g_optClientAcidOutline = false;       // Skeetoscript spit acid range estimate (default off)
int g_optClientAcidOutlineRadius = 75;     // UNVERIFIED; cycle 60/75/90/105
int g_optClientAcidOutlineWidth = 3;       // outline stroke px 1..4 (default 3)
int g_optClientAcidOutlineColor = 0;       // 0 green (original)
#include "shared/skeeto_render_effects.h"
// DissCiHurtNote — skeeto_no_corpse.h
// client_infected_hp / client_dmg_* / client_force_* / client_disable_* → skeeto_client_visual_settings.*
int g_clientFlashlightBrightnessQ = 1; // 0..12 quarter steps; applied only with force flashlight
bool g_optCrashGuardAutoClearDecals = false; // periodic r_cleardecals; default off
int g_optCrashGuardClearDecalsInterval = 60; // 30/60/90/120 seconds
DWORD g_crashGuardClearDecalsLastAt = 0;
bool g_crashGuardClearDecalsImmediate = false;
// client_silent_si* → skeeto_clientux_settings.*
bool g_optClientIdleFlashlight = false; // remember own flashlight state, undo the idle bot's change
bool g_optClientIdleViewRestore = false; // restore view after idle takeover
bool g_optClientIdlePersonRestore = false; // restore native first/third-person camera
// wmodel_scale* → skeeto_clientux_settings.*
int g_wmsMenuSel = 0; // 0 master, 1 si, 2 common
bool g_optClientIdleWepRestore = false; // restore weapon slot after idle takeover
bool g_optClientHoldSemiFire = false; // hold primary attack to keep a semi-auto firing
bool g_optClientHoldSemiAac = false; // optional conservative synthetic cadence
// Cadence step for that feature. Index -> base ms: 0=50, 1=90, 2=130, 3=160, 4=200, 5=250, each with the
// listed jitter span. Server macro policies vary; jitter alone does not bound detection risk.
// Optional AAC uses a slower press floor and a longer release without changing weapon logic.
static constexpr int kHoldSemiRateCount = 6;
static constexpr DWORD kHoldSemiRateBase[kHoldSemiRateCount] = { 50, 90, 130, 160, 200, 250 };
static constexpr DWORD kHoldSemiRateSpan[kHoldSemiRateCount] = { 10, 20, 40, 40, 60, 50 };
int g_holdSemiRate = kHoldSemiRateDefault;
bool g_optShotgunReloadPump = false;  // auto reload while a pump shotgun is in hand
bool g_optShotgunReloadAuto = false;  // auto reload while an auto shotgun is in hand
bool g_optClientSiSpawnHud = false;
bool g_optClientSiProximityHud = false;
int g_siWarnStyle = 0; // 0=text, 1=transparent SI icon
bool g_siWarnAbs = false;
int g_siWarnAlign = 4; // 上中，与其它 HUD 的标准布局语义一致
int g_siWarnOffX = 0;
int g_siWarnOffY = 72;
int g_siWarnScale = 100;
// 砍舌提示 HUD（SkeetoScript 第 2 页 [3]，设置页 kMenuPageTongueCutHud）。默认关。
bool g_optClientTongueCutHud = false;
int g_tongueCutStyle = 0; // 0 文字 1 透明图标（同特感预警）
bool g_tongueCutAbs = false;
int g_tongueCutAlign = 4;
int g_tongueCutOffX = 0;
int g_tongueCutOffY = 300;
int g_tongueCutScale = 100;
bool g_tongueCutReady = true;
bool g_tongueCutResult = true;
bool g_tongueCutNetComp = true;
int g_tongueCutOffsetMs = 0;  // 正数 = 提前
int g_tongueCutFlashMs = 250;
int g_tongueCutAdjSel = 2;    // 菜单 -/+ 目标：0 偏移 1 时长 2 大小（不存 ini）
bool g_optClientDspLock = false; // 听声辨位: block dsp_volume writes so it stays 0
bool g_optClientDspOff = false;  // sub-option of it: also force dsp_off 1
// Idle-flashlight module state (all touched on the game/Paint thread only).
// g_idleFlashWantOn is the baseline; g_idleFlashArmed is what lets the pump act.
// They are separate on purpose: a captured baseline must NOT make the pump act
// while the bot still owns the pawn, and an unarmed 0 timestamp must never be
// treated as "due now".
// Last EF_DIMLIGHT while we were actually playing. Remote idle events often
// arrive after the bot already changed the pawn light — prefer this over the
// Mute flashlight click (EmitSound) for the idle/restore window, plus a short tail.
bool g_optClientLowAmmoSound = false; // low-ammo click on each shot below 20% mag
bool g_optClientLowHealthCue = false; // red screen fade at 39% HP (once until healed)
bool g_optClientHealFade = false;     // green screen fade on pills / adrenaline
bool g_optClientEmptyMagSound = false;// dry-fire cue when mag empty / last round
bool g_optClientShellImpact = false;  // shell casing impact (Shell Impact Sounds)
bool g_optClientClankReload = false;  // mag drop on reload (Clank!)
// client_*_volume matrix → skeeto_clientux_settings.*
int g_soundVolumeMenuSel = 0; // category index across the mixer pages
int g_soundVolumeAuxSel = -1; // hit / background / safe / last, or none
constexpr int kAudioMixerConVarCount = 21; // master + 17 categories + hit + safe + last-man music
void* g_audioMixerVars[kAudioMixerConVarCount]{};
DWORD g_audioMixerSyncAt = 0;
bool g_optSpotlightVision = false;    // client-only keyed omni dlight
int g_spotlightBrightnessPct = 115;   // 20–200%; default brighter than v1
int g_spotlightRadius = 350;           // Source units, 250–1200; GPU cost scales sharply with lit area
int g_spotlightColorR = 235;
int g_spotlightColorG = 240;
int g_spotlightColorB = 230;
int g_spotlightMenuSel = 0;            // 0=brightness 1=radius 2/3/4=RGB
// g_optLocalViewRoll → skeeto_listen_local_settings.*
bool g_optParry = false;
bool g_optParryWhiteFlash = true;
int g_parryFlashDurationTenths = 2;
bool g_optParryHunter = true;
bool g_optParryJockey = true;
bool g_optParryLevel = true;
bool g_optParryRock = true;
bool g_optParryTongue = false;
bool g_optParryBoomer = false;
bool g_optParryWitch = false;
bool g_optParrySkeet = true;
bool g_optParryMeleeSkeet = true;
// supply_scan_* settings → skeeto_scan_outline_settings.*
char g_parrySoundSelected[96]{}; // empty = random; sound-relative skeeto/parry/name
bool g_parrySoundScanned = false;
bool g_optIncapRoll = false;
bool g_optLadderStep = false;
bool g_optJockeyLeap = false;
bool g_optGunReverb = false;
bool g_optGunFeel = false;
int g_gunFeelPreset = 0;
int g_gunFeelGain = 55;
bool g_optScorch = false;
// local_view_roll_* → skeeto_listen_local_settings.*
int g_viewRollAdjSel = 0;             // setup page -/+: 0 angle, 1 threshold
bool g_optFinaleRescueHud = false;    // finale rescue countdown HUD
bool g_optThrowNoticeHud = false;     // actual networked projectiles; bounded recv queue
bool g_throwNoticeHudAbs = false;
int g_throwNoticeHudAlign = 4;
int g_throwNoticeHudOffX = 0;
int g_throwNoticeHudOffY = 108;
unsigned long g_voiceHudFontId = 0;
int g_voiceHudFontTall = 0;
// Skeeto TAB board (自定义 HUD 第 5 页 [7]，设置页 kMenuPageTabBoard)。默认关。
// Panel style shared by the TAB board and the chapter stats panel: one struct, one
// menu page body / digit handler, separate INI keys. Paint only reads the struct and
// the constant preset tables below. Defaults reproduce the pre-style look exactly.
static int PsClamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Style page [1]..[7]; custom RGB is set by console command, and [7] resets the
// style while retaining that RGB value.
static bool PanelStyleMenuDigit(PanelStyle* st, const PanelStyle& def, int digit) {
	switch (digit) {
	case 1: st->bg = (PsClamp(st->bg, 0, kPsBgCustom) + 1) % kPsBgN; return true;
	case 2: st->alpha = st->alpha >= 100 ? 60 : PsClamp((st->alpha / 10 + 1) * 10, 60, 100); return true;
	case 3: st->accent = (PsClamp(st->accent, 0, kPsAccentN - 1) + 1) % kPsAccentN; return true;
	case 4: st->text = (PsClamp(st->text, 0, kPsTextN - 1) + 1) % kPsTextN; return true;
	case 5: st->border = (PsClamp(st->border, 0, kPsBorderN - 1) + 1) % kPsBorderN; return true;
	case 6: st->zebra = !st->zebra; return true;
	case 7: {
		const int cr = st->cr, cg = st->cg, cb = st->cb;
		*st = def;
		st->cr = cr; st->cg = cg; st->cb = cb;
		return true;
	}
	default: return false;
	}
}

bool PanelStyleMenuDigitBridge(PanelStyle* st, const PanelStyle& def, int digit) {
	return PanelStyleMenuDigit(st, def, digit);
}

const wchar_t* PanelStyleBgName(int i) {
	switch (i) {
	case 1: return UiText(UiId::PsBgBlack, L"纯黑");
	case 2: return UiText(UiId::PsBgBlue, L"深蓝");
	case 3: return UiText(UiId::PsBgPurple, L"深紫");
	case 4: return UiText(UiId::PsBgGreen, L"墨绿");
	case kPsBgCustom: return UiText(UiId::PsBgCustom, L"自定义");
	default: return UiText(UiId::PsBgDefault, L"深灰蓝（默认）");
	}
}

const wchar_t* PanelStyleAccentName(int i) {
	switch (i) {
	case 1: return UiText(UiId::PsAccBlue, L"天蓝 + 金");
	case 2: return UiText(UiId::PsAccViolet, L"紫罗兰 + 粉");
	case 3: return UiText(UiId::PsAccOrange, L"橙红 + 明黄");
	case 4: return UiText(UiId::PsAccSilver, L"银白 + 青");
	default: return UiText(UiId::PsAccTeal, L"青绿 + 琥珀（默认）");
	}
}

const wchar_t* PanelStyleTextName(int i) {
	switch (i) {
	case 1: return UiText(UiId::PsTextWhite, L"纯白");
	case 2: return UiText(UiId::PsTextWarm, L"暖白");
	case 3: return UiText(UiId::PsTextGray, L"浅灰");
	default: return UiText(UiId::PsTextCool, L"冷白（默认）");
	}
}

const wchar_t* PanelStyleBorderName(int i) {
	switch (i) {
	case 0: return UiText(UiId::PsBorderNone, L"无");
	case 2: return UiText(UiId::PsBorderThick, L"粗");
	default: return UiText(UiId::PsBorderThin, L"细（默认）");
	}
}
int g_tbCmdDone = 0;           // menu [7]/[8]/[9] digit after a verified TAB bind
DWORD g_tbCmdDoneUntil = 0;
// Edit-keys list Skeeto section (菜单样式第 2 页 [3])。特例：默认开（INI 无此键即开）。
// g_optKbListSection -> skeeto_menu_shell_settings.*
bool g_optKillFeed = false; // kill list HUD; event ingest only
int g_optKillFeedStyle = 0; // 0 classic glass / 1 CS2 comic
bool g_killFeedAbs = false;
int g_killFeedAlign = 2;
int g_killFeedOffX = 0;
int g_killFeedOffY = 0;
int g_killFeedScale = 100;
int g_killFeedSiLang = 2; // 0=English, 1=Chinese, 2=follow UI.
int g_killFeedSide = 0; // 0 right, 1 left. Default matches the current right edge.
int g_killFeedIconStyle = 2; // 0=clear silhouette, 1=game/mod HUD icons, 2=game/mod mirrored (default; matches pre-3-way look)
bool g_killFeedIconModeLoaded = false; // INI had killfeed_icon_mode: ignore legacy killfeed_icon_style
bool g_optWitchStartleHud = false;     // witch_harasser_set screen banner
bool g_witchStartleHudAbs = false;
int g_witchStartleHudAlign = 4;
int g_witchStartleHudOffX = 0;
int g_witchStartleHudOffY = 90;
int g_witchStartleHudFont = 20;
int g_witchStartleHudScale = 100;
unsigned long g_witchStartleFontId = 0;
int g_witchStartleFontTall = 0;
DWORD g_witchStartleUntil = 0;
DWORD g_witchStartleT0 = 0;
wchar_t g_witchStartleName[24]{};
// survivor_glow_* / glow_* → skeeto_glow_settings.*
int g_survivorGlowRenderSel = 0;       // 0=brightness, 1=blur
bool g_optTankRockNotice = false; // ability_use ability_throw ticket rail
static constexpr int kTankRockNoticeMax = 4;
struct TankRockNoticeSlot {
	int userId = 0;
	DWORD t0 = 0;
	DWORD until = 0;
	int kind = 0; // 0 unknown, 1 右键砖, 2 E砖, 3 R砖
};
bool g_optDirectorPhaseHud = false;
bool g_optRouteProgressHud = false;
int g_routeProgressMode = 0; // 0: threshold notices (default), 1: live percentage
// Event 只留下最近一次命令。1=查这一章，2=停止并收起提示。Paint 再消费。
bool g_routeProgressAbs = false;
int g_routeProgressX = 0, g_routeProgressY = 120;
int g_dirPhaseHudAlign = 4;
bool g_dirPhaseHudAbs = false;
int g_dirPhaseHudOffX = 0;
int g_dirPhaseHudOffY = 122;
int g_dirPhaseHudFont = 24;
int g_dirPhaseHudScale = 100;
int g_dirPhaseHudMode = 1;           // 1 = flash 5s on change, 2 = always on
unsigned long g_dirPhaseFontId = 0;
int g_dirPhaseFontTall = 0;
bool g_optCustomDirectorHud = false;  // our 8-player intensity bars (no vanilla cvar)
// Main-menu-only Background Engine. Missing config key stays disabled.
// g_optBackgroundEngine -> skeeto_background_settings.*
bool g_optMainMenuUi = false;
// g_optSktCvarRemember -> skeeto_escmenu_settings.*
// g_optPluginPlatform -> skeeto_menu_shell_settings.*
static int g_pluginPlatformCmdOverride = -1; // -skeeto_plugin_platform 0/1 for this launch; -1 absent, -2 invalid
void PluginMenuPaintPump(int mode);
bool PluginMenuRefresh();

#include "settings/skeeto_nativeui_settings.h"
#include "ui_main/skeeto_mainui_layout.h"
#include "ui_main/skeeto_mainui_sliders.h"
#include "ui_main/skeeto_mainui_shortcuts.h"
#include "ui_main/skeeto_mainui_slot_paint.h"
#include "ui_main/skeeto_mainui_home_view.h"
#include "ui_main/skeeto_mainui_config.h"
#include "ui_main/skeeto_mainui_hub.h"
#include "ui_main/skeeto_mainui_widgets_pump.h"
#include "ui_main/skeeto_mainui_paint.h"
#include "ui_main/skeeto_mainui_home_paint.h"
#include "bus/skeeto_mainui_paint_bus_externs.h"
int g_mainUiButtonLimit = 256;
std::atomic_bool g_mainUiMenuContext{false}; // Published by Paint; worker only reads.
std::atomic_bool g_mainUiInputReady{false};
// background_* persisted keys -> skeeto_background_settings.*
void* g_backgroundVolumeVar = nullptr;
std::atomic_bool g_backgroundCoreInitialized{false};
std::atomic_bool g_backgroundShutdownPending{false};
std::atomic_int g_backgroundPauseRequest{-1}; // console -> Paint: 0 resume, 1 pause, 2 toggle
static bool g_backgroundScanAttempted = false;
// Config Override: loose cfg/skeeto_*.cfg + vanilla exec each chapter. Default off.

bool SurvivorGlowWanted() {
	if (g_optSurvivorGlowAlways) return true;
	for (int i = 0; i < kTeamHudCharMax; ++i)
		if (g_survivorGlowColor[i] >= 0) return true;
	return false;
}

// Fast gate: skip the whole custom HUD paint block when nothing is enabled (menu layout preview still runs).
bool NativeWorldNamesWanted() {
	return g_optNativeWorldNames && !g_worldHudRealism
		&& g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
}

bool TeamWorldNamesWanted() {
	return g_optTeamWorldNames && !g_optHideAllWorldHud && !g_worldHudRealism
		&& g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
}

static bool HudAnyCustomPaintWanted() {
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return false;
	if (g_menuVisible && !g_menuParked) {
		if (HudLayoutSubPage()) return true;
		switch (g_menuPage) {
		case 5: case 12: case 13: case 14: case 15: case 17:
		case 21: case 22: case 23: case 24: case 27: case 28: case 29: case 30: case 32: case 33: case 35: case 36: case 39: case 40: case 41: case kMenuPageBwSelfHud: case 43: case kMenuPageMemoryHud: case kMenuPageBossPresenceHud: case kMenuPageSiPresenceHud: case kMenuPageWitchStartleHud: case kMenuPageThrowNoticeHud: case kMenuPageVoiceHud: case kMenuPageUpgradeAmmoHud: case kMenuPageKillFeed: case kMenuPageMateLast: case kMenuPageMateLow: case kMenuPageMateSave: case kMenuPageForceCvar: case kMenuPageColorCorrection: case kMenuPageBotNames: case kMenuPageBotNameEdit: case kMenuPageTankRockNotice: case kMenuPageSilentSi: case kMenuPageTabBoard: case kMenuPageChapStats:
		case kMenuPageTabBoardStyle: case kMenuPageChapStatsStyle: case kMenuPageChapStatsScoreHud:
		case kMenuPageOverlayAmmo: case kMenuPageOverlayReload: case kMenuPageOverlayFireGate:
	case kMenuPageOverlayHud:
		case kMenuPageChapStatsSize: case kMenuPageChapStatsDisplay:
		case kMenuPageRouteProgressHud:
		case kMenuPageDamageSourceHud:
		case kMenuPageFriendlyFireHud:
		case kMenuPageSiAggroHud:
		case kMenuPageWitchRageHud:
		case kMenuPageBossDmgBoardHud:
		case kMenuPageIgniteHud:
		case kMenuPageWitchHpHud:
		case kMenuPageLaserRoundNotice:
		case kMenuPageWorldTankPredict:
			return true;
		}
	}
	if (LastMusicNoticeWanted()) return true;
	if (CacheOffloadHudWanted()) return true;
	if (SignalHudWanted() || skeeto_nav::PresentationActive() || g_optSupplyRadar || g_optElim || g_optClock || g_optSpeed || g_optTimer || g_optMapHud || g_optNetGraphHud || g_optMemoryHud
		|| g_optSiPresenceTotal || g_optSiPresenceSmoker || g_optSiPresenceCommon
		|| g_bossPresence.tank || g_bossPresence.witch) return true;
	if (g_overlayHudSettings.AnyEnabled()) return true;
	if (NativeWorldNamesWanted() || TeamWorldNamesWanted() || g_optTeamHud || (!g_worldHudRealism && g_optTeamWorldHud)
		|| g_optWorldFriendlyFire || g_optWorldFriendlyFireDmgNum || g_capHudSettings.enabled || g_optReviveHud || g_optInteractHud
		|| g_optTankTargetHud || g_optDamageSourceHud || g_optFriendlyFireHud || g_optAdrenHud || g_optShoveHud
		|| g_optSiAggroHud || g_optWitchRageHud || g_optWitchHpHud || g_optBossDmgBoardHud || g_optIgniteHud
		|| (g_optFireGateHud && (g_fireGateHudReload || g_fireGateHudFire)) || g_optHazMolotov || g_optHazBileJar || g_optHazSpitter) return true;
	if (g_optAmmoHud || g_optAmmoHudSecClip || g_optItemHud) return true;
	if (g_ammoGfxStyle != 0) return true;
	if (g_optUpgradeAmmoHud) return true;
	if (g_optBwSelfHud) return true;
	if (g_optCustomDirectorHud || g_optDirectorPhaseHud) return true;
	if (g_optRouteProgressHud && (g_routeProgressMode == 1
		? skeeto_nav::ProgressPercent() >= 0 : skeeto_nav::ProgressNotice() != 0)) return true;
	if (LaserRoundNoticePending()) return true;
	if (g_optSupplyScanHud && g_supplyScanHudLive) return true;
	if (g_optClientLowAmmoSound || g_optClientEmptyMagSound) return true;
	if (g_optClientSilentSi) return true;
	if ((g_optClientSilentSi && (g_optClientSiSpawnHud || g_optClientSiProximityHud))
		|| HudMenuPage(kMenuPageSiWarningHud)) return true;
	if (g_optClientShellImpact || (g_optClientClankReload && ClientUxDelayedSfxPending())) return true;
	if (g_optClientLowHealthCue || ClientUxScreenFadePending()) return true;
	if (ScriptExtrasActive()) return true;
	if (g_optClientThrowLand || TankRockPathEnabled()) return true;
	if (g_optClientAcidOutline) return true;
	if (g_optClientTongueCutHud) return true;
	if (g_optClientNoCorpseSi || g_optClientNoCorpseCi) return true;
	if (g_optClientDmgNum || DamageKillHudWanted() || g_optClientInfectedHp || g_optStaggerHud) return true;
	if (g_optWorldTankPredict
		&& (g_optWorldTankPredictTimer || g_optWorldTankPredictFacing
			|| g_optWorldTankPredictRange || g_optWorldTankPredictTarget)
		&& !g_optHideAllWorldHud && !g_optPauseSampling) return true;
	if (SurvivorGlowWanted()) return true;
	if (g_optThrowNoticeHud) return true;
	if (g_optVoiceHud) return true;
	if (g_optKillFeed) return true;
	if (TabBoardShowing()) return true;
	if (g_chapStatsSettings.enabled || ChapStatsLiveWanted()) return true; // avatar prefetch + held/preview panel
	if (g_optMateLastLife || g_optMateSave || g_optMateLowHp) return true;
	const DWORD now = SkeetoAnimationMs();
	if (g_optKillStreakHud && g_killStreakShowUntil > now) return true;
	if ((g_optWorldWitchKill && g_worldWitchNotice.until > now)
		|| (g_optWorldTankKill && g_worldTankNotice.until > now)
		|| (g_optWorldRescue && g_worldRescueNotice.until > now)
		|| (g_optWorldMeleeSkeet && g_worldMeleeSkeetNotice.until > now)
		|| (g_optWorldLevel && g_worldLevelNotice.until > now)
		|| (g_optWorldSkeet && g_worldSkeetNotice.until > now)
		|| (g_optWorldTongueCut && g_worldTongueCutNotice.until > now)
		|| ((g_optWorldMeleeCrown || g_optWorldCrown) && g_worldCrownNotice.until > now)
		|| (g_optWorldTankSlayer && g_worldTankSlayerNotice.until > now)
		|| WorldNoticeRockSkeetActive(now)
		|| g_optWorldActionProgress || (g_optWorldBileMark && g_worldBileAnyActive)
		|| g_optWorldBlackWhite
		|| (g_optWorldWitchStartle && g_worldWitchStartleAny)) return true;
	if (g_optFinaleRescueHud && FinaleRescueHudIsLive()) return true;
	if (TankNoticeFlashActive(now)) return true;
	if (ThrowNoticeHudFlashActive(now)) return true;
	if (g_optWitchStartleHud && g_witchStartleUntil && now < g_witchStartleUntil) return true;
	if (g_optDirectorPhaseHud && DirectorPhaseHudFlashActive()) return true;
	if (g_optTankRockNotice && TankRockNoticeAnyLive()) return true;
	if (CfXhairWanted()) return true;
	return false;
}


// kEfNoDraw / kRenderNone — see skeeto_render_effects.h
unsigned long g_hudFont = 0;
int g_hudFontTall = 0;
int g_hudFontLang = -1;
static int g_hudLayoutFontTall = 0;
// clock fonts → skeeto_clock_hud.cpp
// speed/timer fonts → skeeto_elim_hud.cpp
char g_mapHudLayoutStem[80]{};
wchar_t g_mapHudLayoutLine1[80]{};
wchar_t g_mapHudLayoutLine2[80]{};
int g_mapHudLayoutW1 = 0, g_mapHudLayoutW2 = 0;
int g_mapHudLayoutH1 = 0, g_mapHudLayoutH2 = 0;
int g_mapHudLayoutInner = 0, g_mapHudLayoutPanelW = 0, g_mapHudLayoutPanelH = 0;
int g_mapHudLayoutChapPct = 0, g_mapHudLayoutGaugeSegs = 8;
int g_mapHudLayoutScale = -1;
int g_mapHudLayoutFontBase = -1;
unsigned long g_hudSubFont = 0;
int g_hudSubFontTall = 0;
unsigned long g_menuFont = 0;
int g_menuFontTall = 0;
int g_menuFontFlags = -1;
int UiBgA() {
	int a = g_uiBgAlpha * 255 / 100;
	if (a < 40) a = 40;
	if (a > 255) a = 255;
	return a;
}

void MenuShellInvalidateFont() {
	g_menuFont = 0;
	g_menuFontTall = 0;
	g_menuFontFlags = -1;
}


// ClampElimHud / ClampSpeedHud / ClampTimerHud → skeeto_elim_hud_settings.cpp

// void ClampClockHud → skeeto_clock_hud.cpp

int HudClampScale(int s);
void HudClampFont(int* font);
// ClampNetGraphHud → skeeto_netgraph_hud.cpp

// NetGraphHudInvalidateFont → skeeto_netgraph_hud.cpp

// void ClockInvalidateFont → skeeto_clock_hud.cpp

static void SpeedResetPos() {
	g_speedAlign = 5;
	g_speedOffX = 0;
	g_speedOffY = 48;
	g_speedAbs = false;
}
static void TimerResetPos() {
	g_timerAlign = 4;
	g_timerOffX = 0;
	g_timerOffY = 10;
	g_timerAbs = false;
}
void AdrenHudResetPos() {
	g_adrenHudAlign = 5;
	g_adrenHudOffX = 0;
	g_adrenHudOffY = 140;
	g_adrenHudAbs = false;
}
void ShoveHudResetPos() {
	g_shoveHudAlign = 5;
	g_shoveHudOffX = 0;
	g_shoveHudOffY = 220;
	g_shoveHudAbs = false;
}
void FireGateHudResetPos() {
	g_fireGateHudOffX = 0;
	g_fireGateHudOffY = 0;
	g_fireGateHudAbs = true; // always absolute from center after first place
}


void DirectorPhaseHudResetPos() {
	g_dirPhaseHudAlign = 4;
	g_dirPhaseHudOffX = 0;
	g_dirPhaseHudOffY = 122;
	g_dirPhaseHudAbs = false;
}

// KillStreakHudResetPos → skeeto_killstreak_hud.cpp
// KillStreakHudClear → skeeto_killstreak_hud.cpp








void DirHudResetPos() {
	g_dirHudAbs = false;
	g_dirHudX = 0;
	g_dirHudY = 14;
}


void ClampAmmoHud() {
	ClampHudAbsCoord(g_ammoHudAbs, &g_ammoHudOffX, &g_ammoHudOffY, 0, 7680);
	if (g_ammoHudFont < kElimFontMin) g_ammoHudFont = kElimFontMin;
	if (g_ammoHudFont > kElimFontMax) g_ammoHudFont = kElimFontMax;
}

void ClampBwSelfHud() {
	if (g_bwSelfHudAlign < 0) g_bwSelfHudAlign = 0;
	if (g_bwSelfHudAlign > 5) g_bwSelfHudAlign = 5;
	ClampHudAbsCoord(g_bwSelfHudAbs, &g_bwSelfHudOffX, &g_bwSelfHudOffY, -400, 600);
	g_bwSelfHudScale = HudClampScale(g_bwSelfHudScale);
}



void HudNudgeAbs(bool* abs, int* ox, int* oy, int align, int dx, int dy) {
	if (!dx && !dy) return;
	if (abs && ox && oy && !*abs) {
		int sw = 0, sh = 0;
		if (SurfGetScreenSize(&sw, &sh)) {
			int x = 0, y = 0;
			HudPlacePanel(sw, sh, 240, 72, align, *ox, *oy, &x, &y);
			*ox = x;
			*oy = y;
			*abs = true;
		}
	}
	if (ox) *ox += dx;
	if (oy) *oy += dy;
	if (ox && *ox < 0) *ox = 0;
	if (oy && *oy < 0) *oy = 0;
	if (ox && *ox > 7680) *ox = 7680;
	if (oy && *oy > 4320) *oy = 4320;
	RequestDeferredSettingsSave(GetTickCount() + 400);
}

static const wchar_t* HudAlignName6(int a) {
	static constexpr UiTextList<6> k = {{
		{UiId::Text_4a90093f, L"左上"},
		{UiId::Text_0ab9940d, L"右上"},
		{UiId::Text_538b387e, L"左下"},
		{UiId::Text_13a2a54c, L"右下"},
		{UiId::Text_c345c03e, L"上中"},
		{UiId::Text_fe25e98e, L"下中"}
	}};
	if (a < 0 || a > 5) return k[0];
	return k[a];
}

void ClampHud6(int* align, int* ox, int* oy, int* font, bool abs) {
	if (*align < 0) *align = 0;
	if (*align > 5) *align = 5;
	const bool mid = (*align == 4 || *align == 5);
	ClampHudAbsCoord(abs, ox, oy, mid ? -400 : 0, mid ? 400 : 600);
	if (*font < kElimFontMin) *font = kElimFontMin;
	if (*font > kElimFontMax) *font = kElimFontMax;
}

void ClampMapHud() { ClampHud6(&g_mapHudAlign, &g_mapHudOffX, &g_mapHudOffY, &g_mapHudFont, g_mapHudAbs); }
void ClampReviveHud() { ClampHud6(&g_revHudAlign, &g_revHudOffX, &g_revHudOffY, &g_revHudFont, g_revHudAbs); }
void ClampInteractHud() {
	ClampHud6(&g_optInteractHudAlign, &g_interactHudOffX, &g_interactHudOffY, &g_interactHudFont,
		g_optInteractHudAbs);
	g_interactHudScale = HudClampScale(g_interactHudScale);
}
void ClampAdrenHud() { ClampHud6(&g_adrenHudAlign, &g_adrenHudOffX, &g_adrenHudOffY, &g_adrenHudFont, g_adrenHudAbs); }
void ClampShoveHud() { ClampHud6(&g_shoveHudAlign, &g_shoveHudOffX, &g_shoveHudOffY, &g_shoveHudFont, g_shoveHudAbs); }
void ClampFireGateHud() {
	ClampHudAbsCoord(g_fireGateHudAbs, &g_fireGateHudOffX, &g_fireGateHudOffY, -2000, 2000);
	if (g_fireGateHudSize < 36) g_fireGateHudSize = 36;
	if (g_fireGateHudSize > 180) g_fireGateHudSize = 180;
	if (g_fireGateHudSide < 0) g_fireGateHudSide = 0;
	if (g_fireGateHudSide > 3) g_fireGateHudSide = 3;
}



int HudFontPx(int base) {
	const int autoPct = g_hudResolutionScalePct;
	int n = (base * autoPct + 50) / 100;
	return n < 1 ? 1 : n;
}

void HudClampFont(int* font) {
	if (!font) return;
	if (*font < kHudFontMin) *font = kHudFontMin;
	if (*font > kHudFontMax) *font = kHudFontMax;
}

// int ClockDateLayoutTall → skeeto_clock_hud.cpp

static bool MenuFontKeyHeld() {
	return (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0
		|| (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0
		|| (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0
		|| (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0
		|| (GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0
		|| (GetAsyncKeyState(VK_RCONTROL) & 0x8000) != 0;
}

static bool MenuShiftHeld() {
	return MenuFontKeyHeld();
}
static bool MenuCtrlHeld() {
	return (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
}
void ClampWitchStartleHud() {
	ClampHud6(&g_witchStartleHudAlign, &g_witchStartleHudOffX, &g_witchStartleHudOffY,
		&g_witchStartleHudFont, g_witchStartleHudAbs);
	g_witchStartleHudScale = HudClampScale(g_witchStartleHudScale);
}
// ClampDirectorPhaseHud → skeeto_director_phase_hud.cpp

static void HudPlacePanel(int sw, int sh, int pw, int ph, int align, int ox, int oy, int* x, int* y) {
	int px = ox, py = oy;
	if (align == 4 || align == 5)
		px = (sw - pw) / 2 + ox;
	else if (align == 1 || align == 3)
		px = sw - pw - ox;
	if (align == 2 || align == 3 || align == 5)
		py = sh - ph - oy;
	if (px < 0) px = 0;
	if (py < 0) py = 0;
	if (px + pw > sw) px = sw - pw;
	if (py + ph > sh) py = sh - ph;
	*x = px;
	*y = py;
}

static void HudNudge6(int align, int* ox, int* oy, int dx, int dy) {
	if (!dx && !dy) return;
	if (align == 1 || align == 3) dx = -dx;
	if (align == 2 || align == 3 || align == 5) dy = -dy;
	const bool mid = (align == 4 || align == 5);
	const int oxLo = mid ? -400 : 0;
	const int oxHi = mid ? 400 : 600;
	int nx = *ox + dx;
	int ny = *oy + dy;
	if (nx < oxLo) nx = oxLo;
	if (nx > oxHi) nx = oxHi;
	if (ny < 0) ny = 0;
	if (ny > 600) ny = 600;
	*ox = nx;
	*oy = ny;
	RequestDeferredSettingsSave(GetTickCount() + 400);
}

void ElimInvalidateFont() {
	g_hudFont = 0;
	g_hudFontTall = 0;
	g_hudFontLang = -1;
	ClientDmgNumInvalidateFonts();
}

void ElimTankDedupClear() {
	memset(g_elimTankDedup, 0, sizeof(g_elimTankDedup));
	memset(g_elimTankUnmatchedAt, 0, sizeof(g_elimTankUnmatchedAt));
}

void ElimHudMarkFontDirty() {
	ElimInvalidateFont();
}

static void ElimRememberMap(const char* mapName) {
	if (!mapName || !mapName[0]) {
		g_elimLastMap[0] = 0;
		return;
	}
	strncpy(g_elimLastMap, mapName, sizeof(g_elimLastMap) - 1);
	g_elimLastMap[sizeof(g_elimLastMap) - 1] = 0;
}

// Chapter load / same-map wipe reload. Mode 1 never clears here.
// Mode 0 skips a same-map LevelInit so campaign wipes do not look like a new chapter.
static void ElimOnChapterLoad(const char* mapName) {
	const bool sameMap = mapName && mapName[0] && g_elimLastMap[0]
		&& _stricmp(g_elimLastMap, mapName) == 0;
	DamageKillHudOnChapter(sameMap);
	if (g_elimMode == 1 || g_elimMode == 3) {
		ElimRememberMap(mapName);
		return;
	}
	if (g_elimMode == 2) {
		ElimResetCounts();
		ElimRememberMap(mapName);
		return;
	}
	if (!sameMap)
		ElimResetCounts();
	ElimRememberMap(mapName);
}

void ElimOnMissionLost() {
	DamageKillHudOnMissionLost();
	if (g_elimMode == 2)
		ElimResetCounts();
}

static void MenuStyleReset() {
	g_uiSizePct = 100;
	g_uiAlignX = 0;
	g_uiAlignY = 1;
	g_uiBgAlpha = 90;
	g_uiBg = 0;
	g_uiText = 0;
	g_uiTitle = 0;
	g_uiFont = 20;
	g_uiOutline = 1;
	MenuShellInvalidateFont();
}
char g_gameL4d2Dir[MAX_PATH]{}; // .../Left 4 Dead 2/left4dead2
// First-run: issue bind [ "skeeto_menu" once (existing ini never overwritten).
bool g_needDefaultMenuBind = false;
// g_menuDefaultBindDone -> skeeto_menu_shell_settings.*

void Log(const char* fmt, ...) {
	if (!DebugLogWanted() || !g_log) return;
	va_list ap; va_start(ap, fmt);
	vfprintf(g_log, fmt, ap);
	fputc('\n', g_log);
	// Always flush early boot lines so crashes leave a trail; later throttle.
	static int s_logLines = 0;
	++s_logLines;
	if (s_logLines <= 64 || (s_logLines & 15) == 0)
		fflush(g_log);
	va_end(ap);
}

static void BackgroundLogBridge(const char* text) {
	if (text && text[0]) Log("%s", text);
}




static bool BackgroundCoreWanted() {
	return g_optBackgroundEngine;
}

static bool BackgroundEnsureInitialized() {
	if (g_backgroundCoreInitialized.load(std::memory_order_acquire)) return true;
	if (!BackgroundCoreWanted() || g_backgroundShutdownPending.load(std::memory_order_acquire))
		return false;
	SkeetoBackgroundInitialize(g_gameL4d2Dir, &BackgroundLogBridge);
	g_backgroundCoreInitialized.store(true, std::memory_order_release);
	return true;
}

static void BackgroundUseAssets() {
	if (!BackgroundEnsureInitialized()) return;
	if (!SkeetoBackgroundEnabled()) {
		SkeetoBackgroundSetRandomStart(g_optBackgroundRandomStart);
		SkeetoBackgroundSetMp4Advance(g_optBackgroundMp4Advance);
		SkeetoBackgroundSelect(g_backgroundId);
		SkeetoBackgroundSetFit(g_backgroundFit);
		SkeetoBackgroundSetVolume(g_backgroundVolume);
		SkeetoBackgroundSetEnabled(true);
	} else {
		SkeetoBackgroundSetMp4Advance(g_optBackgroundMp4Advance);
	}
}

void BackgroundApplyConfig() {
	BackgroundSyncVolumeFromConVar();
	if (!BackgroundCoreWanted()) {
		if (g_backgroundCoreInitialized.load(std::memory_order_acquire)) {
			SkeetoBackgroundSetMenuActive(false);
			SkeetoBackgroundSetEnabled(false);
			SkeetoBackgroundSignalStop();
			g_backgroundShutdownPending.store(true, std::memory_order_release);
		}
		g_backgroundScanAttempted = false;
		BackgroundRestoreOriginal();
		return;
	}
	if (!BackgroundEnsureInitialized()) return;
	BackgroundUseAssets();
}

void BackgroundSyncVolumeFromConVar() {
	if (!g_backgroundVolumeVar) return;
	int volume = ConVarReadIntBounded(g_backgroundVolumeVar, 0, 100);
	if (volume < 0 || volume > 100 || volume == g_backgroundVolume) return;
	g_backgroundVolume = volume;
	SkeetoBackgroundSetVolume(volume);
	// Persist the native ConVar change into the existing Skeeto settings too,
	// but coalesce disk I/O through the established deferred-save path.
	RequestDeferredSettingsSave(GetTickCount() + 800);
}

// Decoder teardown may wait for Media Foundation. Keep that wait off EngineVGui::Paint.
// Re-enable during the short handoff window is honored after the old worker has exited.
static void BackgroundLifecyclePump() {
	SkeetoSafeMusicLifecyclePump();
	SkeetoLastMusicLifecyclePump();
	if (!g_backgroundShutdownPending.exchange(false, std::memory_order_acq_rel)) return;
	if (g_backgroundCoreInitialized.exchange(false, std::memory_order_acq_rel)) {
		SkeetoBackgroundShutdown();
	}
	g_backgroundScanAttempted = false;
	if (!BackgroundCoreWanted()) return;
	BackgroundApplyConfig();
	if (g_backgroundCoreInitialized.load(std::memory_order_acquire)) {
		if (g_optBackgroundEngine) SkeetoBackgroundPreloadLoose();
	}
}

void LogClose() {
	if (!g_log) return;
	fflush(g_log);
	fclose(g_log);
	g_log = nullptr;
}

void LogOpenIfEnabled() {
	if (!DebugLogWanted()) {
		LogClose();
		return;
	}
	if (g_log) return;
	char dir[MAX_PATH]{};
	SkeetoGameRoot(dir, sizeof(dir));
	char logp[MAX_PATH]{};
	snprintf(logp, sizeof(logp), "%s\\skeeto.log", dir[0] ? dir : ".");
	g_log = fopen(logp, "a");
}

static void SettingsFilePath(char* out, size_t n) {
	char dir[MAX_PATH]{};
	SkeetoGameRoot(dir, sizeof(dir));
	snprintf(out, n, "%s\\skeeto_setting.ini", dir[0] ? dir : ".");
}

static void ResolveGameDir() {
	g_gameL4d2Dir[0] = 0;
	char mod[MAX_PATH]{};
	SkeetoGameRoot(mod, sizeof(mod));
	if (!mod[0]) return;
	snprintf(g_gameL4d2Dir, sizeof(g_gameL4d2Dir), "%s\\left4dead2", mod);
}

// =============================================================================
// Settings IO — SaveSettings / LoadSettings / PumpDeferredSettings.
// Do not call from IN_KeyEvent. Paint may run PumpDeferredSettings after HUD
// batches (debounced); keep atomic file replace on the game/Paint thread.
// =============================================================================
void SaveSettings() {
	if (SkeetoSettingsFirstRegistrationFailure().reason) return;
	CrashMark(kBcSettings);
	ClientVisualSettingsClampDmgCrit();
	ClampCacheOffloadHud();
	char path[MAX_PATH]{};
	SettingsFilePath(path, sizeof(path));
	SettingsFileSave save(path);
	FILE* f = save.Stream();
	if (!f) return;
	TexXhairRememberCurrent();
	const char* ci = DlcGetSelected("ci");
	const char* si = DlcGetSelected("si");
	const char* ff = DlcGetSelected("ff");
	const char* fx = DlcGetSelected("fx");
	save.WritePreservedNotes();
	if (!SkeetoSettingsSaveAll(f)) return;
	if (!save.Commit()) return;
	Log("settings: saved ci=%s si=%s ff=%d/%s sound=%d sfxVol=%d icon=%d hitMode=%d siVis=%d siSnd=%d killFx=%d fx=%s xhair=%d ring=%d",
		(ci && ci[0]) ? ci : "off", (si && si[0]) ? si : "off",
		g_optFf ? 1 : 0, (ff && ff[0]) ? ff : "off",
		g_optSound ? 1 : 0, g_optSfxVol, g_optIcon ? 1 : 0, g_optHitMode,
		g_optSiVisual ? 1 : 0, g_optSiSound ? 1 : 0, g_optKillFx ? 1 : 0,
		(fx && fx[0]) ? fx : "off", g_xhairSettings.enabled ? 1 : 0, g_xhairSettings.ringEnabled ? 1 : 0);
}

static void PumpDeferredSettings() {
	if (ConsumeDeferredSettingsSaveIfDue()) SaveSettings();
}

void CycleSoundVolStep(int dir) {
	static const int kSteps[4] = { 1, 5, 10, 20 };
	int idx = 2;
	for (int i = 0; i < 4; ++i) {
		if (kSteps[i] == g_optClientSoundVolStep) { idx = i; break; }
	}
	idx = (idx + (dir >= 0 ? 1 : 3)) % 4;
	g_optClientSoundVolStep = kSteps[idx];
}

static int CycleWrap(int v, int lo, int hi) {
	int n = v + 1;
	if (n > hi) n = lo;
	return n;
}

static int CycleWrapDir(int v, int lo, int hi, int dir) {
	if (hi < lo) return lo;
	if (v < lo || v > hi) v = lo;
	if (dir < 0) return v <= lo ? hi : v - 1;
	return v >= hi ? lo : v + 1;
}

static int CycleStep(int v, int lo, int hi, int step) {
	int n = v + step;
	if (n > hi) n = lo;
	return n;
}

int CycleStepBridge(int v, int lo, int hi, int step) {
	return CycleStep(v, lo, hi, step);
}

int ClampAdd(int v, int d, int lo, int hi) {
	v += d;
	if (v < lo) v = lo;
	if (v > hi) v = hi;
	return v;
}

// dx/dy are screen-space (right/down positive).
void ElimNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_elimAbs, &g_elimOffX, &g_elimOffY, g_elimAlign, dx, dy);
}

// void ClockNudgeScreen → skeeto_clock_hud.cpp

// NetGraphHudNudgeScreen → skeeto_netgraph_hud.cpp

void SpeedNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_speedAbs, &g_speedOffX, &g_speedOffY, g_speedAlign, dx, dy);
}

void TimerNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_timerAbs, &g_timerOffX, &g_timerOffY, g_timerAlign, dx, dy);
}

static const int kKillStreakWindows[] = { 3, 5, 8, 10, 20, 30, 60, 0 };
static constexpr int kKillStreakWindowCount = sizeof(kKillStreakWindows) / sizeof(kKillStreakWindows[0]);

static void ClampKillStreakWindow() {
	for (int i = 0; i < kKillStreakWindowCount; ++i)
		if (g_killStreakWindowSec == kKillStreakWindows[i]) return;
	g_killStreakWindowSec = 8;
}


// CycleKillStreakWindow → skeeto_killstreak_hud.cpp
// KillStreakHudNudgeScreen → skeeto_killstreak_hud.cpp

void AdrenHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_adrenHudAbs, &g_adrenHudOffX, &g_adrenHudOffY, g_adrenHudAlign, dx, dy);
}
void ShoveHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_shoveHudAbs, &g_shoveHudOffX, &g_shoveHudOffY, g_shoveHudAlign, dx, dy);
}
void FireGateHudNudgeScreen(int dx, int dy) {
	if (!dx && !dy) return;
	g_fireGateHudAbs = true;
	g_fireGateHudOffX += dx;
	g_fireGateHudOffY += dy;
	ClampFireGateHud();
	RequestDeferredSettingsSave(GetTickCount() + 800);
}

// DirectorPhaseHudNudgeScreen → skeeto_director_phase_hud.cpp


void DirHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_dirHudAbs, &g_dirHudX, &g_dirHudY, 4, dx, dy);
}


static void LoadSettings() {
	SkeetoSettingsResetAll();
	// Ordered load preparation also clears live state and initializes adjacent config owners.
	skeeto_nav::ResetDefaults();
	skeeto_nav::RadarResetDefaults();
	HitFeedbackSettingsResetDefaults();
	XhairResetSettingsDefaults();
	PerfGuardSettingsResetDefaults();
	MemoryHudResetRuntime();
	SiPresenceHudResetSample();
	SignalHudReset();
	KillStreakSettingsResetDefaults();
	SatelliteHudSettingsResetDefaults();
	TeamWorldHudSettingsResetDefaults();
	NoticeHudSettingsResetDefaults();
	TankNoticeResetSettings();
	TankNoticeResetFlashes();
	VoiceHudResetForSettingsLoad();
	KillFeedSettingsResetDefaults();
	MateAlertSettingsResetDefaults();
	ListenLocalSettingsResetDefaults();
	ClientVisualSettingsResetDefaults();
	DamageKillHudResetDefaults();
	ThrowLandSettingsResetDefaults();
	ScanOutlineSettingsResetDefaults();
	EscMenuSettingsResetDefaults();
	NativeUiLoadDefaults();
	g_optMainMenuUi = false;
	g_optMainUiRememberServers = g_optMainUiServerQuery = g_optMainUiBattleArchive = false;
	g_mainUiQuickMode = 0;
	g_mainUiQuickDifficulty = 1;
	g_mainUiAccent = 0;
	g_mainUiBackdrop = 0;
	MainUiLayoutReset();
	DirectorPhaseSettingsResetDefaults();

	char path[MAX_PATH]{};
	SettingsFilePath(path, sizeof(path));
	SettingsFileRead settings;
	bool migratedLegacySettings = false;
	// Migrate legacy Necola DLC / HSTM settings filename once.
	if (!settings.Open(path)) {
		char dir[MAX_PATH]{};
		SkeetoGameRoot(dir, sizeof(dir));
		char legacy[MAX_PATH]{};
		snprintf(legacy, sizeof(legacy), "%s\\hstm_killfeed_settings.ini", dir[0] ? dir : ".");
		if (settings.Open(legacy)) {
			migratedLegacySettings = true;
			Log("settings: migrating from %s", legacy);
		}
	}
	if (!settings.IsOpen()) {
		Log("settings: no file, styles off -> %s", path);
		g_needDefaultMenuBind = true;
		g_menuDefaultBindDone = false;
		g_optForceMenuBind = true;
		SaveSettings();
		if (g_chapStatsSettings.enabled && g_chapStatsSettings.score)
			ChapStatsScoreLoad();
		return;
	}
	HitFeedbackSettingsLoadBegin();
	NoCorpseSettingsLoadBegin();
	g_killFeedIconModeLoaded = false;
	HudHideSettingsLoadBegin();
	ElimHudSettingsLoadBegin();
	TeamWorldHudSettingsLoadBegin();
	SatelliteHudSettingsLoadBegin();
	NoticeHudSettingsLoadBegin();
	PerfGuardSettingsLoadBegin();
	ClientVisualSettingsLoadBegin();
	GlowSettingsLoadBegin();
	HudGateSettingsLoadBegin();
	ClockSettingsLoadBegin();
	OverlayHudSettingsLoadBegin();
	AmmoMapHudSettingsLoadBegin();
	CapHudSettingsLoadBegin();
	XhairSettingsLoadBegin();
	while (char* line = settings.Next()) {
		SkeetoSettingsLoadLine(line);
		settings.IsDuplicate(); // Track legacy duplicates for rewrite; dispatch still sees every line.
	}
	settings.Close();
	if (OverlayHudSettingsLoadEnd()) {
		RequestDeferredSettingsSave(GetTickCount());
	}
	if (AmmoMapHudSettingsLoadEnd()) {
		RequestDeferredSettingsSave(GetTickCount());
	}
	HitFeedbackSettingsLoadEnd();
	NavigationSettingsLoadEnd();
	if (HitFeedbackConsumeLegacyPtDispMigration())
		migratedLegacySettings = true;
	XhairSettingsLoadEnd();
	MenuShellClampSfxVol();
	ClampXhair();
	MenuShellClampStyle();
	ClampListenOpts();
	ClampKillStreakWindow();
	HitFeedbackClampStreakWindow();
	ClampLaserRoundHud();
	ClampSupplyScanHud();
	TeamWorldHudSettingsLoadEnd();
	SatelliteHudSettingsLoadEnd();
	ElimHudSettingsLoadEnd();
	ClampClockHud();
	NetGraphSettingsLoadEnd();
	ClampSiWarningHud();
	ClampTongueCutHud();
	ClampMemoryHud();
	ClampCacheOffloadHud();
	ClampSiPresenceHud();
	ClampVoiceHud();
	ClampMapHud();
	CapHudSettingsLoadEnd();
	ClampReviveHud();
	TankTargetHudClamp();
	DamageSourceHudClamp();
	FriendlyFireHudClamp();
	SiAggroHudClamp();
	WitchRageHudClamp();
	WitchHpHudClamp();
	BossDmgBoardClamp();
	IgniteHudClamp();
	ClampAdrenHud();
	ClampShoveHud();
	ClampFireGateHud();
	ClampHazHud();
	ClampFinaleHud();
	ClampTankNoticeHud();
	ClampTankRockNoticeHud();
	ClampWitchStartleHud();
	ClampDirectorPhaseHud();
	ClampLocalViewRollAngle();
	ClampLocalViewRollSpeed();
	if (g_survivorGlowBrightnessPct < 50) g_survivorGlowBrightnessPct = 50;
	if (g_survivorGlowBrightnessPct > 200) g_survivorGlowBrightnessPct = 200;
	if (g_survivorGlowBlurPct < 50) g_survivorGlowBlurPct = 50;
	if (g_survivorGlowBlurPct > 200) g_survivorGlowBlurPct = 200;
	g_clockScale = HudClampScale(g_clockScale);
	g_memoryHudScale = HudClampScale(g_memoryHudScale);
	g_siPresenceHudScale = HudClampScale(g_siPresenceHudScale);
	g_ammoHudScale = HudClampScale(g_ammoHudScale);
	g_itemHudScale = HudClampScale(g_itemHudScale);
	if (g_itemHudAlign < 0) g_itemHudAlign = 0;
	if (g_itemHudAlign > 5) g_itemHudAlign = 5;
	ClampHudAbsCoord(g_itemHudAbs, &g_itemHudOffX, &g_itemHudOffY, -400, 600);
	g_mapHudScale = HudClampScale(g_mapHudScale);
	g_revHudScale = HudClampScale(g_revHudScale);
	g_adrenHudScale = HudClampScale(g_adrenHudScale);
	g_shoveHudScale = HudClampScale(g_shoveHudScale);
	g_hazHudScale = HudClampScale(g_hazHudScale);
	g_finaleHudScale = HudClampScale(g_finaleHudScale);
	g_dirHudScale = HudClampScale(g_dirHudScale);
	HudClampFont(&g_dirHudFont);
	g_memoryHudLayoutFont = g_memoryHudFont;
	g_siPresenceHudLayoutFont = g_siPresenceHudFont;
	TankNoticeSettingsLoadEnd();
	ClockSettingsLoadEnd();
	HudClampFont(&g_memoryHudLayoutFont);
	HudClampFont(&g_siPresenceHudLayoutFont);
	HudClampFont(&g_revHudLayoutFont);
	HudClampFont(&g_adrenHudLayoutFont);
	HudClampFont(&g_shoveHudLayoutFont);
	HudClampFont(&g_hazHudLayoutFont);
	HudClampFont(&g_finaleHudLayoutFont);
	HudClampFont(&g_dirHudLayoutFont);
	g_killStreakHudScale = HudClampScale(g_killStreakHudScale);
	HudClampFont(&g_killStreakHudFontTitle);
	HudClampFont(&g_killStreakHudFontCount);
	if (g_teamHudFont < kTeamHudFontMin) g_teamHudFont = kTeamHudFontMin;
	if (g_teamHudFont > kTeamHudFontMax) g_teamHudFont = kTeamHudFontMax;
	if (g_teamHudSel < 0) g_teamHudSel = 0;
	if (g_teamHudSel > kTeamHudSelSelf) g_teamHudSel = kTeamHudSelSelf;
	if (g_teamHudShow != kTeamHudShowSelf) g_teamHudShow = kTeamHudShowAll;
	if (g_teamHudShow == kTeamHudShowSelf) g_teamHudSel = kTeamHudSelSelf;
	if (g_teamHudMaxOthers < 1) g_teamHudMaxOthers = 1;
	if (g_teamHudMaxOthers > kTeamHudCardMax) g_teamHudMaxOthers = kTeamHudCardMax;
	if (g_staggerHudStyle < 0 || g_staggerHudStyle > 1) g_staggerHudStyle = 0;
	ClientVisualSettingsClampDmgCrit();
	TeamHudClampStyleScale();
	for (int i = 0; i < kTeamHudCardMax; ++i)
		ClampHudAbsCoord(true, &g_teamHudX[i], &g_teamHudY[i], 0, 7680);
	ClampHudAbsCoord(true, &g_selfHudX, &g_selfHudY, 0, 7680);
	ClampAmmoHud();
	ClampAmmoGfxHud();
	OverlayHudClampSettings();
	ClampUpgradeAmmoHud();
	ClampBwSelfHud();
	ClampKillFeed();
	ClampMateAlert();
	HudHideFinishSettings();
	if (!g_workshopId[0]) {
		strncpy(g_workshopId, kSkeetoWorkshopIdDefault, sizeof(g_workshopId) - 1);
		g_workshopId[sizeof(g_workshopId) - 1] = 0;
	}
	for (int i = 0; i < kBotNameCount; ++i)
		BotNameRefreshUtf8(i);
	// Old single toggle (dissolve=1, no ci key) → both SI and CI/Witch on.
	if (!NoCorpseHadDissolveCiKey() && g_optClientCorpseDissolve)
		g_optClientCorpseDissolveCi = true;
	// Pairwise mutex with no-corpse. Keep dissolve; leave file until user edits.
	if (g_optClientCorpseDissolve && g_optClientNoCorpseSi)
		g_optClientNoCorpseSi = false;
	if (g_optClientCorpseDissolveCi && g_optClientNoCorpseCi)
		g_optClientNoCorpseCi = false;
	if (g_optClientDspLock && g_optGunFeel)
		g_optGunFeel = false;
	if (migratedLegacySettings || ElimHudSettingsNeedsSaveRewrite() || settings.SkippedDuplicates())
		SaveSettings();
	if (g_chapStatsSettings.enabled && g_chapStatsSettings.score)
		ChapStatsScoreLoad();
	Log("settings: loaded ci=%s si=%s ff=%d sound=%d sfxVol=%d icon=%d hitMode=%d siVis=%d siSnd=%d killFx=%d fx=%s xhair=%d ring=%d",
		DlcGetSelected("ci")[0] ? DlcGetSelected("ci") : "off",
		DlcGetSelected("si")[0] ? DlcGetSelected("si") : "off",
		g_optFf ? 1 : 0, g_optSound ? 1 : 0, g_optSfxVol, g_optIcon ? 1 : 0, g_optHitMode,
		g_optSiVisual ? 1 : 0, g_optSiSound ? 1 : 0, g_optKillFx ? 1 : 0,
		DlcGetSelected("fx")[0] ? DlcGetSelected("fx") : "off",
		g_xhairSettings.enabled ? 1 : 0, g_xhairSettings.ringEnabled ? 1 : 0);
}

void* GetIface(const char* mod, const char* name) {
	HMODULE h = GetModuleHandleA(mod);
	if (!h) return nullptr;
	auto fn = (CreateInterfaceFn)GetProcAddress(h, "CreateInterface");
	return fn ? fn(name, nullptr) : nullptr;
}

void* VGet(void* inst, int idx) { return (*(void***)inst)[idx]; }

// Execute rights cannot be proven by reading: page query with a short per-page cache
// of positive answers (skmem::ExecutableAt), so repeated vtable-slot checks are free.
__declspec(noinline) bool IsExec(void* p) {
	return skmem::ExecutableAt(p, (uintptr_t)_ReturnAddress());
}

// Guarded one-byte read instead of VirtualQuery: same answer for the first byte
// (guard pages now fail), but cost no longer depends on the heap region size.
__declspec(noinline) bool PtrCommitted(const void* p) {
	return skmem::ProbeAt(p, (uintptr_t)_ReturnAddress());
}





static void* EvVt(void* ev, int idx) { return (*(void***)ev)[idx]; }

const char* EvName(void* ev) {
	using Fn = const char*(__thiscall*)(void*);
	return ((Fn)EvVt(ev, 1))(ev);
}
int EvInt(void* ev, const char* k, int def) {
	using Fn = int(__thiscall*)(void*, const char*, int);
	return ((Fn)EvVt(ev, 6))(ev, k, def);
}
bool EvBool(void* ev, const char* k, bool def) {
	using Fn = bool(__thiscall*)(void*, const char*, bool);
	return ((Fn)EvVt(ev, 5))(ev, k, def);
}
float EvFloat(void* ev, const char* k, float def) {
	using Fn = float(__thiscall*)(void*, const char*, float);
	return ((Fn)EvVt(ev, 8))(ev, k, def);
}
const char* EvStr(void* ev, const char* k, const char* def) {
	using Fn = const char*(__thiscall*)(void*, const char*, const char*);
	return ((Fn)EvVt(ev, 9))(ev, k, def);
}







// Remote mod-ban: Left4DHooks l4d2_addons_eclipse is FCVAR_NOTIFY only — the client
// never has that ConVar. Engine copies SVC_ServerInfo+0x5D into server_spawn.vanilla.
// sv_pure whitelist is a second lock. Recheck on event / connect / LevelInit / map-enter.
std::atomic_bool g_pureSuppress{ false };
std::atomic<int> g_eclipseVanilla{ -1 }; // -1 unknown, 0 addons on, 1 vanilla
std::atomic_bool g_policyDirty{ false };
static uint8_t** s_pureClientState = nullptr;
static uint32_t s_pureWlOff = 0;
static bool s_pureResolved = false;
static bool s_pureResolveOk = false;


static bool IsKnownMpGamemodeCstr(const char* s) {
	if (!s) return false;
	static const char* kModes[] = {
		"coop", "realism", "versus", "survival", "scavenge", "holdout", nullptr
	};
	for (int i = 0; kModes[i]; ++i) {
		if (_stricmp(s, kModes[i]) == 0) return true;
	}
	return false;
}

static bool IsReadableLowerName(const char* s, int maxLen) {
	char buf[32];
	if (!s || maxLen <= 0 || maxLen >= (int)sizeof(buf)) return false;
	// One guarded copy; a string that is not terminated within the buffer is rejected.
	if (!skmem::CopyCStr(buf, sizeof(buf), s)) return false;
	int len = 0;
	for (int i = 0; i < maxLen; ++i) {
		const char c = buf[i];
		if (!c) break;
		if (!((c >= 'a' && c <= 'z') || c == '_')) return false;
		++len;
	}
	return len >= 3 && len <= 16;
}

static const char* ConVarReadKnownGamemode(void* var) {
	if (!var) return nullptr;
	static const int kParentOff[] = { 0x1C, 0x18 };
	static const int kStrOff[] = { 0x24, 0x20, 0x28 };
	for (int i = 0; i < 2; ++i) {
		void* parent = *(void**)((uint8_t*)var + kParentOff[i]);
		if (!parent) parent = var;
		for (int j = 0; j < 3; ++j) {
			const char* s = nullptr;
			if (!skmem::Copy(&s, (uint8_t*)parent + kStrOff[j], sizeof(s))) continue;
			if (!IsReadableLowerName(s, 24)) continue;
			if (IsKnownMpGamemodeCstr(s)) return s;
		}
	}
	return nullptr;
}

void* FindCvarVar(const char* name) {
	if (!g_cvar || !name) return nullptr;
	using FindVarFn = void*(__thiscall*)(void*, const char*);
	static FindVarFn s_fn = nullptr;
	if (!s_fn) {
		s_fn = (FindVarFn)VGet(g_cvar, 12); // ICvar::FindVar; FindCommandBase is [10]
		if (!s_fn || !IsExec((void*)s_fn)) return nullptr;
	}
	return s_fn(g_cvar, name);
}

const char* ReadMpGamemode() {
	static void* s_var = nullptr;
	if (!s_var) s_var = FindCvarVar("mp_gamemode");
	if (!s_var) return nullptr;
	return ConVarReadKnownGamemode(s_var);
}

// engine.dll GetClientState: A1 [cl] / add eax,8 / ret. Whitelist at body+imm from
static char* FindModCString(const char* module, const char* needle) {
	HMODULE h = GetModuleHandleA(module);
	if (!h || !needle || !needle[0]) return nullptr;
	auto dos = (PIMAGE_DOS_HEADER)h;
	auto nt = (PIMAGE_NT_HEADERS)((uint8_t*)h + dos->e_lfanew);
	auto base = (uint8_t*)h;
	const size_t size = (size_t)nt->OptionalHeader.SizeOfImage;
	const size_t nlen = strlen(needle);
	if (nlen == 0 || nlen >= size) return nullptr;
	for (size_t i = 0; i + nlen < size; ++i) {
		if (base[i] != (uint8_t)needle[0]) continue;
		if (memcmp(base + i, needle, nlen) == 0)
			return (char*)(base + i);
	}
	return nullptr;
}

// the "The server is using sv_pure = 0 (no whitelist)" printer. Not FindVar.
static void ResolveEngineSvPure() {
	if (s_pureResolved) return;
	s_pureResolved = true;
	HMODULE h = GetModuleHandleA("engine.dll");
	if (!h) {
		Log("sv_pure policy: engine.dll not loaded");
		return;
	}
	char* str = FindModCString("engine.dll", "The server is using sv_pure = 0 (no whitelist)");
	if (!str) {
		Log("sv_pure policy: printer string missing — fail-open");
		return;
	}
	auto dos = (PIMAGE_DOS_HEADER)h;
	if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE) return;
	auto nt = (PIMAGE_NT_HEADERS)((uint8_t*)h + dos->e_lfanew);
	if (!nt || nt->Signature != IMAGE_NT_SIGNATURE) return;
	uint8_t* code = (uint8_t*)h + nt->OptionalHeader.BaseOfCode;
	const size_t codeSize = (size_t)nt->OptionalHeader.SizeOfCode;
	if (!codeSize || codeSize > 16u * 1024u * 1024u) return;
	const uint32_t imm = (uint32_t)(uintptr_t)str;
	uint8_t* push = nullptr;
	for (size_t i = 0; i + 5 <= codeSize; ++i) {
		if (code[i] == 0x68 && *(uint32_t*)(code + i + 1) == imm) {
			push = code + i;
			break;
		}
	}
	if (!push) {
		Log("sv_pure policy: printer xref missing — fail-open");
		return;
	}
	for (int back = 12; back <= 96; ++back) {
		if (push < code + (size_t)back) break;
		uint8_t* p = push - back;
		if (p[0] != 0xE8 || p[5] != 0x83 || p[6] != 0xB8 || p[11] != 0x00)
			continue;
		const uint32_t off = *(uint32_t*)(p + 7);
		if (off < 0x1000 || off > 0x80000)
			continue;
		const int32_t rel = *(int32_t*)(p + 1);
		uint8_t* getCl = p + 5 + rel;
		if (!IsExec(getCl) || getCl[0] != 0xA1 || getCl[5] != 0x83
			|| getCl[6] != 0xC0 || getCl[7] != 0x08 || getCl[8] != 0xC3)
			continue;
		uint8_t** slot = *(uint8_t***)(getCl + 1);
		if (!slot || !PtrCommitted(slot))
			continue;
		s_pureClientState = slot;
		s_pureWlOff = off;
		s_pureResolveOk = true;
		Log("sv_pure policy: CClientState+0x%x via engine printer", off);
		return;
	}
	Log("sv_pure policy: printer decode failed — fail-open");
}

// -2 unread (fail-open), 0 no whitelist, 1 partial, 2 full. L4D2 NULL == sv_pure 0.
static int ReadClientSvPureMode() {
	ResolveEngineSvPure();
	if (!s_pureResolveOk || !s_pureClientState)
		return -2;
	if (!PtrCommitted(s_pureClientState))
		return -2;
	uint8_t* raw = *s_pureClientState;
	if (!raw || !PtrCommitted(raw + 8))
		return -2;
	uint8_t* cl = raw + 8;
	if (!PtrCommitted(cl + s_pureWlOff + sizeof(void*) - 1))
		return -2;
	void* wl = *(void**)(cl + s_pureWlOff);
	if (!wl)
		return 0;
	if (!PtrCommitted(wl))
		return -2;
	uint8_t* entire = (uint8_t*)wl + 0x88;
	if (PtrCommitted(entire) && *entire)
		return 2;
	return 1;
}

bool SkeetoFeaturesOn() {
	return !g_pureSuppress.load(std::memory_order_relaxed);
}

void SktCvarEnsureLoaded();
void SktCvarClearPins();

static void PurePolicyApply(bool lock, int eclipse, int pureMode, const char* mode, const char* trigger) {
	const bool was = g_pureSuppress.exchange(lock);
	if (lock == was) return;
	if (lock) {
		MenuForceClose();
		NetGraphHudApplyVanilla(false);
		SktCvarSuspendLive();
		Log("eclipse=%d sv_pure=%d mp_gamemode=%s — Skeeto features off (mod-ban policy) [%s]",
			eclipse, pureMode, mode ? mode : "?", trigger);
	} else {
		SktCvarResumeLive();
		if (g_optNetGraphHud) NetGraphHudApplyVanilla(true);
		Log("server policy clear — Skeeto features on (eclipse=%d sv_pure=%d mp_gamemode=%s) [%s]",
			eclipse, pureMode, mode ? mode : "?", trigger);
	}
}

void PurePolicyRecheck(const char* trigger) {
	const char* mode = ReadMpGamemode();
	g_worldHudRealism = mode && _stricmp(mode, "realism") == 0;
	const bool listen = ListenIsHost();
	const int eclipse = g_eclipseVanilla.load(std::memory_order_relaxed);
	const int pureMode = ReadClientSvPureMode();
	const bool lock = !listen && (eclipse == 1 || pureMode >= 1);
	Log("mod-ban probe: eclipse=%d sv_pure=%d lock=%d listen=%d gamemode=%s [%s]",
		eclipse, pureMode, lock ? 1 : 0, listen ? 1 : 0, mode ? mode : "?", trigger ? trigger : "?");
	PurePolicyApply(lock, eclipse, pureMode, mode, trigger);
}

// Edge-triggered on Paint. LevelInit also rechecks on the game thread.
static void TickPurePolicy(bool connected, bool ingame) {
	if (g_paintTid && GetCurrentThreadId() != g_paintTid)
		return;

	static bool wasConnected = false;
	static bool wasInGame = false;

	if (!connected) {
		if (wasConnected) {
			g_eclipseVanilla.store(-1, std::memory_order_relaxed);
			g_policyDirty.store(false, std::memory_order_relaxed);
			if (g_pureSuppress.exchange(false)) {
				SktCvarResumeLive();
				Log("server policy: disconnected — Skeeto features re-enabled");
			}
			IdleSwapHudClearQuiet();
			FreeCamEndSession();
			FpbEndSession();
			// Drop menu black-hold so disconnect→homepage cannot open under a stuck cover.
			BackgroundResetHoldBudget();
			// L4D2 无 game_disconnect 事件；退服清理只靠已验证的 !connected 边沿。
			TpsAimRequestReset();
			LastMusicRequestReset();
			g_campaignMapEpoch.fetch_add(1, std::memory_order_relaxed);
			g_mainUiBattlePending = false;
			LaserRoundRequestClear();
			WorldTankPredictClear();
			EscUiSetServerMax(0);
			if (TryAcquireSRWLockExclusive(&g_mainUiServerLock)) {
				g_mainUiCurrentServer = MainUiServerRecord{};
				ReleaseSRWLockExclusive(&g_mainUiServerLock);
			}
		}
		wasConnected = false;
		wasInGame = false;
		g_worldHudRealism = false;
		return;
	}

	const bool connectEdge = !wasConnected;
	const bool mapEdge = ingame && !wasInGame;
	const bool eventEdge = g_policyDirty.exchange(false, std::memory_order_relaxed);
	wasConnected = true;
	wasInGame = ingame;

	if (connectEdge || eventEdge || mapEdge) {
		const char* why = connectEdge ? "connect" : (eventEdge ? "server_spawn" : "map_enter");
		PurePolicyRecheck(why);
	}
}


// Use ClientCmd (idx 7) only for general cmds. ClientCmd_Unrestricted bypasses
// FCVAR_CLIENTCMD_CAN_EXECUTE. L4D2 VEngineClient013 index is 107 (not 105).




// Same trick as the working SourceMod hit-feedback plugin:
// clear FCVAR_CHEAT on r_screenoverlay, and allow ClientCmd to run it.



bool CvarWriteValue(const char* name, const char* value);





// =============================================================================










// L4D2 ConVar (Necola CvarsB.h): m_fValue +0x2C, m_nValue +0x30.
// Do not scan nearby slots: 0.1f's bits look like a pointer, so a heuristic skip
// leaves GetFloat() stuck at the default (commons T-pose at high tick).



// Shared write path for skt_cvar / most force-cvar pins.
// Cheat numeric ConVars: poke memory only. EngClientCmd races with flag restore —
// the queued command runs after FCVAR_CHEAT is put back, prints
// "Can't use cheat cvar..." and may refuse the change, while a successful poke
// sticks for the process lifetime (unlike L4N-style ClientCmd-only writes that
// the engine clears on chapter change).
// NOT for r_flashlightbrightness: that needs the renderer command callback —
// see IdleFlashlightBrightWrite / floatCommandPin.


bool TeamWorldNamesReady() {
	return TeamWorldNamesWanted() && g_teamWorldNamesFont && g_teamWorldNamesFontPx == g_teamWorldNamesSize && g_surf && g_entlist
		&& g_engine && EngInGame() && !EngDrawingLoading() && !EngGameUiVisible()
		&& !g_hudPostMissionQuiet && !IdleSwapHudQuietActive()
		&& g_offOrigin >= 0 && g_offOrigin <= 0x4000 && g_offTeam >= 0 && g_offTeam <= 0x4000
		&& g_teamHudGatherPaintAt && GetTickCount() - g_teamHudGatherPaintAt <= 300u;
}




// =============================================================================
// Local play extras (listen-host only) — SI HP bar / survivor model swap
// =============================================================================
// RecvTable / ClientClass → skeeto_engine_helpers.h
// Matches Necola SDK player_info_t layout (L4D2)
bool EntReadable(void* e);
bool MenuEnsureSurf();
bool MenuGdiNow() {
	return g_menuPaintDc && GetCurrentThreadId() == g_menuPaintTid;
}
void* EntGet(int i);
int EntHighestIndex();
void* EntNetworkable(int i);
const char* EntNetClassName(int i);
bool ClientUxIsPlayerPawnClass(const char* name);
void RefreshLocalUserId();
bool VtProtectWrite(void** slot, void* neu, void** prevOut);



extern int g_witchId[8];
wchar_t g_hpTipLine[160]{};
DWORD g_hpTipUntil = 0;
// Remember last menu pick so idle→takeover can re-apply (engine restores old character).

using StaggerActivityFn = int(__thiscall*)(void*, int);
StaggerActivityFn g_staggerActivityFn = nullptr;
static bool g_staggerActivityTried = false;

void StaggerHudResolveActivityFn() {
	if (g_staggerActivityTried) return;
	g_staggerActivityTried = true;
	uintptr_t hits[2]{};
	const int n = CountPat("client.dll",
		"55 8B EC 56 57 8B 7D 08 8B F1 83 FF FF 75 09 5F 83 C8 FF 5E 5D C2 04 00",
		hits, 2);
	if (n == 1 && IsExec((void*)hits[0]))
		g_staggerActivityFn = (StaggerActivityFn)hits[0];
	Log("staggerhud sequence-activity resolver hits=%d fn=%p", n, (void*)g_staggerActivityFn);
}

// =============================================================================
// World HUD: Tank attack prediction (punch timer / facing / look-at).
// Surface + W2S only. No AnimOverlay ABI. Punch gestures use proven m_NetGesture* Recv.
// No Present/D3D, no rock-notice coupling.
// Client/world damage numbers → skeeto_client_dmg_num.cpp

bool VtProtectWrite(void** slot, void* neu, void** prevOut) {
	if (!slot) return false;
	DWORD old = 0;
	if (!VirtualProtect(slot, sizeof(void*), PAGE_EXECUTE_READWRITE, &old))
		return false;
	if (prevOut) *prevOut = *slot;
	*slot = neu;
	DWORD tmp = 0;
	VirtualProtect(slot, sizeof(void*), old, &tmp);
	return true;
}

// wave11 revert: level init + paint boundary back on bus
// Do NOT hook LevelShutdown (exit dialog). Catalog is loaded once on the game thread
// (Paint / first Ensure). LevelInit only registers particle *names* via
// PrecacheParticleSystem (same as Necola) — FindParticleSystem is not enough.
// Overlay / VTF: no warmup; r_screenoverlay at combat time is enough.
bool __fastcall Hooked_ServerLevelInit(void* ecx, void* edx,
	const char* map, const char* ents, const char* oldLevel, const char* landmark,
	bool loadGame, bool background) {
	FastLoadBeforeServerLevelInit(background,map,ents,g_gameL4d2Dir);
	Log("listen: ServerGameDLL LevelInit map=%s (this process is host)", map ? map : "?");
	ListenLocalNotifyServerLevelInit();
	if (g_run.load(std::memory_order_relaxed))
		listen_smoker::BeforeLevelInit(background);
	const bool loaded = !g_origServerLevelInit || g_origServerLevelInit(ecx, edx, map, ents, oldLevel, landmark, loadGame, background);
	if (!loaded) listen_smoker::EndLevel();
	FastLoadAfterServerLevelInit(loaded, background);
	return loaded;
}

void __fastcall Hooked_ServerLevelShutdown(void* ecx, void* edx) {
	FastLoadBeforeServerLevelShutdown();
	if (g_run.load(std::memory_order_relaxed)) {
		listen_smoker::EndLevel();
		ListenLocalNotifyServerLevelShutdown();
	}
	if (g_origServerLevelShutdown)
		g_origServerLevelShutdown(ecx, edx);
	FastLoadAfterServerLevelShutdown();

}

void EnsureServerGameHooks() {
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!GetModuleHandleA("server.dll")) return;
	if (!g_hookServerLevelInit)
		g_hookServerLevelInit = (void*)&Hooked_ServerLevelInit;
	if (!g_hookServerLevelShutdown)
		g_hookServerLevelShutdown = (void*)&Hooked_ServerLevelShutdown;
	void* sg = GetIface("server.dll", "ServerGameDLL005");
	if (!sg || !IfaceAlive(sg)) return;
	void** vt = *(void***)sg;
	if (!vt) return;
	if (vt[2] != g_hookServerLevelInit) {
		void* prev = nullptr;
		if (VtProtectWrite(&vt[2], g_hookServerLevelInit, &prev)) {
			if (prev && prev != (void*)g_origServerLevelInit)
				g_origServerLevelInit = (ServerLevelInitFn)prev;
		}
	}
	if (vt[6] != g_hookServerLevelShutdown) {
		void* prev = nullptr;
		if (VtProtectWrite(&vt[6], g_hookServerLevelShutdown, &prev)) {
			if (prev && prev != (void*)g_origServerLevelShutdown)
				g_origServerLevelShutdown = (ServerLevelShutdownFn)prev;
		}
	}
	if (!g_serverLevelHookLogged && g_origServerLevelInit) {
		g_serverLevelHookLogged = true;
		Log("ServerGameDLL005 hooked LevelInit orig=%p LevelShutdown orig=%p",
			(void*)g_origServerLevelInit, (void*)g_origServerLevelShutdown);
	}
}

void __fastcall Hooked_LevelInitPreEntity(void* ecx, void* edx, const char* mapName) {
	FastLoadOnClientLevelInit(mapName);
	g_campaignMapEpoch.fetch_add(1, std::memory_order_relaxed);
	TpsAimRequestReset();
	// Drop the previous chapter's entity cache before the engine starts rebuilding
	// client entities. The hook itself is shared by the class vtable, but the
	// cached pawn pointers are chapter-local and must not survive address reuse.
	SurvivorGlowUnhook();
	if (g_origLevelInitPre)
		g_origLevelInitPre(ecx, edx, mapName);

	// Loading Paint and round_start may both be absent across a chapter load.
	// Retire the previous trigger edge on the next Paint even in that case.
	LastMusicOnLevelInit();

	if (!g_run.load(std::memory_order_relaxed) || !g_ready.load(std::memory_order_relaxed))
		return;
	ListenOnLevelInit();
	MainUiConsumeExpertPending();
	MainUiQuickTestLoadoutLevelInit(mapName);
	if (!GetModuleHandleA("client.dll") || !GetModuleHandleA("engine.dll"))
		return;

	CrashMark(kBcLevelInit);
	// round_start is not guaranteed across chapter loads; retire TAB's per-round counters here too.
	TabBoardResetCheckpointKills(false);
	// Coalesce all chapter-edge event-manager/recv resets onto the next Paint.
	// LevelInit is a game-thread hook, but the event manager can still rebuild
	// later in the transition; the Paint pump is the stable common boundary.
	HudMapEnterStableArm("LevelInit");
	g_overlayBoundaryClearPending.store(true, std::memory_order_release);
	ElimOnChapterLoad(mapName);

	PurePolicyRecheck("level_init");

	if (SkeetoFeaturesOn()) {
		const DWORD t0 = GetTickCount();
		// Process-lifetime loose catalog only. Optional workshop recovery is
		// owned by Paint and the native addon-completion signal, never this hook.
		DlcEnsureCatalog(g_gameL4d2Dir, false);
		PrecacheSelectedParticles("levelinit");
		Log("LevelInit catalog+precache dt=%ums styles=%d loose=%d GAME=%d catalogMs=%d",
			GetTickCount() - t0,
			DlcGetCatalog()->count,
			DlcLastLooseJsonCount(),
			DlcLastEngineJsonCount(),
			DlcLastReloadMs());
	}
	SpotlightVisionReset(); // renderer clears keyed dlights with the old world
	ClientUxClearNoCorpseTracks();
	ClientUxDissolveDrop();
	ClientUxAcidOutlineClear();
	// Corpse limits must be active before the first death in this map. Other
	// client/render Cvars are reapplied on the first non-loading game Paint.
	if (g_optClientNoCorpseSi || g_optClientNoCorpseCi)
		ClientUxApplyNoCorpseCvars(true);
	ClientUxDmgReset();
	DamageKillHudReset();
	ClientUxClearDelayedSfx();
	ClientUxClearScreenFadeKind(1);
	ClientUxClearScreenFadeKind(2);
	g_silentSiSoundsPrepared = false;
	SilentSiClear();
	TongueCutHudClear();
	if (g_optClientSilentSi)
		SilentSiPrepareSounds();
	WorldNoticeClear();
	TankRockNoticeClear();
	WorldTankPredictClear();
	HazHudClearZones();
	HudHideInvalidate();
	TeamHudMatFlush();
	RoundTimerOnStart();
	FinaleRescueHudClear();
	DirectorPhaseHudReset();
	g_xhairHideUntil = GetTickCount() + 400;
	g_xhairHideScene.store(true, std::memory_order_relaxed);
}


// Hide stock HUD in pieces. Never set WEAPONSELECTION / NEEDSUIT / PLAYERDEAD /
// INVEHICLE / HIDEHUD_ALL — those make slot1–5 stop working.
// Never poke HIDEHUD_MISCSTATUS — that also hides CHudMenu (SourceMod Admin Menu
// and other numbered server menus). Team / weapon / pickup: VGUI named panels only.
static constexpr int kHideHudMask =
	(1 << 3);   // HEALTH (legacy; no longer pinned — kept for restore of old sessions)
// Remote-server only: defer vgui walks + entity HUD while pawn/observer settle after idle-swap.
void IdleSwapHudClearQuiet() {
	g_idleSwapHudQuietUntil = 0;
}

bool IdleSwapHudQuietActive() {
	if (ListenIsHost()) return false;
	const DWORD until = g_idleSwapHudQuietUntil;
	if (!until) return false;
	const DWORD now = GetTickCount();
	if ((LONG)(now - until) >= 0) {
		IdleSwapHudClearQuiet();
		return false;
	}
	// Do not end early on one observer/team sample: remote idle/takeover snapshots can
	// flip several times while VGUI destroys and recreates survivor panels.
	return true;
}

void IdleSwapHudBeginQuiet(const char* why, DWORD ms) {
	if (!why || !ms || ListenIsHost()) return;
	const DWORD now = GetTickCount();
	const bool alreadyQuiet = g_idleSwapHudQuietUntil
		&& (LONG)(now - g_idleSwapHudQuietUntil) < 0;
	// Remote servers can emit a burst of alternating replace events for one
	// transition. Coalesce the burst; synchronous logging here caused visible hitches.
	if (alreadyQuiet) return;
	g_idleSwapHudQuietUntil = now + ms;
	Log("idle-swap hud quiet max=%lums [%s] listen=0", (unsigned long)ms, why);
}

void IdleSwapHudOnSwapEvent(const char* evName, int playerUid, int botUid) {
	if (ListenIsHost()) return; // remote server idle/takeover only
	if (!evName || (playerUid <= 0 && botUid <= 0)) return;
	if (g_localUserId <= 0)
		RefreshLocalUserId();
	if (g_localUserId <= 0 || (playerUid != g_localUserId && botUid != g_localUserId))
		return;
	const bool takeover = (evName[0] == 'b'); // bot_player_replace
	const DWORD ms = takeover ? 700u : 400u;
	IdleSwapHudBeginQuiet(evName, ms);
}

void HudPostMissionQuietBegin(const char* why) {
	SiPresenceHudRequestReset();
	g_hudTransitionQuiet.store(true, std::memory_order_relaxed);
	if (g_hudPostMissionQuiet) return;
	g_hudPostMissionQuiet = true;
	// The static crosshair is an ownerless topmost layered window.  Do not carry
	// that HWND across renderer/map transitions: its UI thread will release it
	// now, and XhairTick recreates it when the new map is no longer loading.
	XhairResetWindowOnBoundary();
	Log("hud post-mission quiet on [%s]", why ? why : "?");
}

void HudPostMissionQuietClear(const char* why) {
	g_hudTransitionQuiet.store(false, std::memory_order_relaxed);
	if (!g_hudPostMissionQuiet) return;
	g_hudPostMissionQuiet = false;
	Log("hud post-mission quiet off [%s]", why ? why : "?");
}

void HudMapEnterStableArm(const char* why) {
	g_localDebugHitboxesApplied = false;
	SiPresenceHudRequestReset();
	if (LaserRoundNoticeEnabled()) LaserRoundRequestArm(); // LevelInit also covers loads with no loading Paint.
	if (why && !strcmp(why, "LevelInit"))
		g_mapRoundStartSeen = false;
	else if (why && !strcmp(why, "round_start"))
		g_mapRoundStartSeen = true;
	g_levelInitResetRequestedAt.store(GetTickCount(), std::memory_order_relaxed);
	g_mapEnterGameThreadResetPending.store(true, std::memory_order_release);
	g_mapEnterCvarReapplyPending.store(true, std::memory_order_release);
	// Drop free-cam flight / FPB decorate before the first new-map view; Paint may lag one frame.
	if (GetCurrentThreadId() == g_paintTid || !g_paintTid) {
		FreeCamEndSession();
		FpbEndSession();
	}
	HudPostMissionQuietClear(why);
}

bool IdleSwapDeferEntityHud(bool menuPreview) {
	if (menuPreview) return false;
	if (g_hudPostMissionQuiet) return true;
	return IdleSwapHudQuietActive();
}

// In-game vgui apply (SetVisible hide/show). Must not use g_paintInGame — HudHideTick runs before PaintCacheLocalPawn updates it.
void PaintCacheLocalPawn() {
	const bool connected = g_engine && EngConnected();
	const bool ingame = g_engine && EngInGame();
	const bool loading = EngDrawingLoading();
	g_paintConnected.store(connected, std::memory_order_relaxed);
	g_paintLoading.store(loading, std::memory_order_relaxed);
	g_paintInGame.store(ingame && !loading, std::memory_order_relaxed);
	LoadChatTimePump(loading, ingame, connected);
	if (!ingame || loading) {
		g_dbgLocalEnt.store(0, std::memory_order_relaxed);
		g_dbgLifeState.store(-1, std::memory_order_relaxed);
		g_dbgLocalTeam.store(-1, std::memory_order_relaxed);
		g_dbgObsMode.store(-1, std::memory_order_relaxed);
		g_dbgIncap.store(-1, std::memory_order_relaxed);
		return;
	}
	const int local = EngLocal();
	g_dbgLocalEnt.store(local, std::memory_order_relaxed);
	int life = -1, team = -1, obs = -1, incap = -1;
	if (local > 0) {
		void* e = EntGet(local);
		uint8_t byte = 0;
		int value = 0;
		// Guarded copies: a pawn can disappear between a probe and a bare field read.
		if (EntRead(e, g_offLifeState, &byte)) life = (int)byte;
		if (EntRead(e, g_offTeam, &value)) team = value;
		if (EntRead(e, g_offObserverMode, &value)) obs = value;
		if (EntRead(e, g_offIsIncapacitated, &byte)) incap = (int)byte;
	}
	g_dbgLifeState.store(life, std::memory_order_relaxed);
	g_dbgLocalTeam.store(team, std::memory_order_relaxed);
	g_dbgObsMode.store(obs, std::memory_order_relaxed);
	g_dbgIncap.store(incap, std::memory_order_relaxed);
}

// Paint owns feature teardown. A loading frame can report disconnected; do
// not consume the connection edge or cancel a pending map entry on that frame.
static void PumpClientWorldExit(bool connected, bool playable, bool loading) {
	static bool hadConnection = false;
	static bool hadPlayableWorld = false;
	const bool disconnected = hadConnection && !connected && !loading && !playable;
	const bool leavingWorld = hadPlayableWorld && !playable;
	if (connected || playable) hadConnection = true;
	hadPlayableWorld = playable;
	if (disconnected) {
		hadConnection = false;
		g_mapEnterGameThreadResetPending.store(false, std::memory_order_release);
		g_mapEnterCvarReapplyPending.store(false, std::memory_order_release);
		g_levelInitResetRequestedAt.store(0, std::memory_order_relaxed);
		DamageKillHudOnDisconnect();
	}
	if (leavingWorld || disconnected) {
		CfXhairBoundaryReset();
		HitFeedbackClearOnMapBoundary();
		TeamHudResetSurvivorSetCache();
		TeamHudResetRuntimeState();
		SignalHudReset();
	}
}

void PumpGameThreadMapEnterReset() {
	if (!g_mapEnterGameThreadResetPending.load(std::memory_order_acquire))
		return;
	if (!g_paintInGame.load(std::memory_order_relaxed)
		|| g_paintLoading.load(std::memory_order_relaxed)) {
		return;
	}
	if (g_mapEnterGameThreadResetPending.exchange(false, std::memory_order_acq_rel)) {
		// This Paint consumes pending before FeedbackCatalogPump can see it.
		// Cancel unfinished work even when no loading Paint preceded this map.
		if (g_feedbackCatalogRecoveryRunning) DlcCatalogRecoveryCancel();
		g_feedbackCatalogRecoveryRunning = false;
		g_feedbackCatalogReadAt = 0;
		g_feedbackCatalogMountState = -1;
		CfXhairBoundaryReset();
		HitFeedbackClearOnMapBoundary();
		SiHealthResetCombatCache();
		TeamHudResetSurvivorSetCache();
		TeamHudResetRuntimeState();
		SignalHudReset();
		// Receiving round_start proves that this listener pod survived the map
		// boundary. Avoid removing and re-adding the whole event set on the same
		// Paint that releases HUDs; only repair a genuinely missing/stale binding.
		if (!g_listening || g_listenerManagerAtRegistration != g_events || !g_mapRoundStartSeen)
			GameEventsEnsureListeners();
		HudPostMissionQuietClear("map-enter-paint");
		Log("map enter: feedback/listener reset on first ready Paint");
	}
}

void PumpBoundaryOverlayClear() {
	if (!g_overlayBoundaryClearPending.load(std::memory_order_acquire))
		return;
	// LevelInit/round_start may request this while the renderer is rebuilding.
	// Keep the request pending until the first non-loading game Paint.
	if (g_paintLoading.load(std::memory_order_relaxed)
		|| g_mapEnterGameThreadResetPending.load(std::memory_order_acquire))
		return;
	if (!g_overlayBoundaryClearPending.exchange(false, std::memory_order_acq_rel))
		return;
	// Only clear an overlay owned by Skeeto. Never disturb a server/mod overlay
	// when this module has no active clear deadline.
	if (g_overlayClearAt)
		HitFeedbackClearOverlay();
}

void ClientUxApplyMapStableCvars() {
	if (!g_mapEnterCvarReapplyPending.load(std::memory_order_acquire))
		return;
	// Without early view, IsDrawingLoadingImage stays up until this freeze
	// clears, so the chapter exec lands at the real start. Early view hides
	// that plaque first; consuming the one-shot exec then lets the later
	// start overwrite it. Chapter changes usually are not frozen here.
	if (FastLoadHoldsFrozenPreview())
		return;
	if (!g_mapEnterCvarReapplyPending.exchange(false, std::memory_order_acq_rel))
		return;
	SktCvarReapplyOnMapEnter();
	ClientUxApplyForceCvars(true);
	g_clientPerfDirty = true;
	ClientPerfPump();
	ClientUxApplyDirectorHud(true);
	NetGraphHudApplyVanilla(g_optNetGraphHud && SkeetoFeaturesOn());
	ClientUxApplyViewRoll(true);
	// Chapter edge: restore earlier preset leftovers, then exec current only.
	CfgOvApply(true);
	// A map may reset the engine circle Cvars. Re-arm only when the ring owns
	// them; a completely disabled crosshair must have zero chapter-edge writes.
	if (g_xhairSettings.enabled || g_xhairSettings.ringEnabled || g_xhairSettings.textureEnabled || XhairEngineHasOverride())
		XhairEngineInvalidate();
}

struct PaintRenderProbeScope {
	bool active = false;
	bool origOpen = false;
	LARGE_INTEGER start{};
	LARGE_INTEGER origStart{};
	LONGLONG origTicks = 0;

	PaintRenderProbeScope() {
		const DWORD until = g_renderProbeUntil.load(std::memory_order_relaxed);
		if (!until) return;
		const DWORD now = GetTickCount();
		if ((LONG)(now - until) >= 0) {
			DWORD expected = until;
			g_renderProbeUntil.compare_exchange_strong(expected, 0,
				std::memory_order_relaxed, std::memory_order_relaxed);
			return;
		}
		active = QueryPerformanceCounter(&start) != 0;
	}

	void OrigBegin() {
		if (!active) return;
		origOpen = QueryPerformanceCounter(&origStart) != 0;
	}

	void OrigEnd() {
		if (!active || !origOpen) return;
		LARGE_INTEGER end{};
		if (QueryPerformanceCounter(&end))
			origTicks += end.QuadPart - origStart.QuadPart;
		origOpen = false;
	}

	~PaintRenderProbeScope() {
		if (!active) return;
		OrigEnd();
		LARGE_INTEGER end{};
		if (!QueryPerformanceCounter(&end) || g_renderProbeQpcFreq <= 0)
			return;
		const LONGLONG totalTicks = end.QuadPart - start.QuadPart;
		const unsigned long long totalUs = (unsigned long long)
			(totalTicks * 1000000LL / g_renderProbeQpcFreq);
		const unsigned long long origUs = (unsigned long long)
			(origTicks * 1000000LL / g_renderProbeQpcFreq);
		const unsigned long long skeetoUs = totalUs > origUs ? totalUs - origUs : 0;
		++g_renderProbeFrames;
		if (totalUs >= 25000u) ++g_renderProbeSlowFrames;
		if (totalUs > g_renderProbeMaxTotalUs) g_renderProbeMaxTotalUs = totalUs;
		if (origUs > g_renderProbeMaxOrigUs) g_renderProbeMaxOrigUs = origUs;
		if (skeetoUs > g_renderProbeMaxSkeetoUs) g_renderProbeMaxSkeetoUs = skeetoUs;
	}
};

// CPlayerLabel draws stock overhead IDs independently of CTargetID. Never park
// its transient player labels: intercept only the validated class Paint slot.
using WorldNamesStockPaintFn = void(__thiscall*)(void*);
using WorldNamesStockDrawFn = void(__thiscall*)(void*,void*,int,int);
static WorldNamesStockDrawFn g_worldNamesStockDraw = nullptr;
static bool g_worldNamesStockForce = false;
static WorldNamesStockPaintFn g_worldNamesStockPaint = nullptr;
static void** g_worldNamesStockSlot = nullptr;
static bool g_worldNamesStockResolved = false;
static bool g_worldNamesStockSuppress = false;
// Called only from the native class Paint on the established game/Paint thread.
// Reuse the at-most-eight survivor slots; keep native team checks and styling.
static void WorldNamesStockDrawTeam(void* self) {
	const int local = EngLocal();
	for (int i = 0; i < kTeamHudMax; ++i) {
		const auto& player = g_teamHudSlots[i];
		if (!player.present || player.isLocal || player.dead || player.ent <= 0 || player.ent > 64 || player.ent == local) continue;
		void* pawn = EntGet(player.ent);
		if (!pawn || pawn != player.sampledPawn || !EntReadable(pawn) || !EntNetworkable(player.ent)) continue;
		g_worldNamesStockDraw(self,pawn,255,0);
	}
}
static void __fastcall Hooked_WorldNamesStockPaint(void* self, void*) {
	if (GetCurrentThreadId() == g_paintTid && g_worldNamesStockSuppress
		&& g_run.load(std::memory_order_relaxed)) { return; }
	if (GetCurrentThreadId() == g_paintTid && g_worldNamesStockForce
		&& g_run.load(std::memory_order_relaxed)) { WorldNamesStockDrawTeam(self); return; }
	if (g_worldNamesStockPaint) g_worldNamesStockPaint(self);
}
void WorldNamesStockPaintTick() {
	g_worldNamesStockSuppress = false;
	g_worldNamesStockForce = false;
	const bool wanted = TeamWorldNamesWanted() || NativeWorldNamesWanted();
	if (wanted && !g_worldNamesStockResolved) {
		const auto base = (const uint8_t*)GetModuleHandleA("client.dll");
		if (!base) return;
		g_worldNamesStockResolved = true;
		// Verified x86 retail client after 2026-11-25: SHA256 4d01ed9f...c835d52d.
		// Fail open on other builds or patched Paint implementations. No signature
		// scan, entity pointer retention, inline detour or guess at a new ABI.
		const auto dos = (const IMAGE_DOS_HEADER*)base;
		if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 4096) return;
		const auto pe = (const IMAGE_NT_HEADERS32*)(base + dos->e_lfanew);
		if (pe->Signature != IMAGE_NT_SIGNATURE || pe->FileHeader.Machine != IMAGE_FILE_MACHINE_I386
			|| pe->FileHeader.TimeDateStamp != 0x6AFCCCABu || pe->OptionalHeader.SizeOfImage != 0x963000u) return;
		static const uint8_t paintHead[] = {0x55,0x8B,0xEC,0x83,0xEC,0x64,0x53,0x56,0x57,0x83,0xCE,0xFF,0x56,0x89,0x4D,0xF8};
		const auto slot = (void**)(base + 0x5D3374);
		const auto col = *(const uint8_t* const*)(base + 0x5D3170);
		if (col != base + 0x6A2C0C || *(const uint32_t*)col != 0) return;
		const auto type = *(const uint8_t* const*)(col + 12);
		static const char playerLabelType[] = ".?AVCPlayerLabel@@";
		if (type < base || type > base + 0x962F00
			|| memcmp((const char*)type + 8, playerLabelType, sizeof(playerLabelType))) return;
		if (*slot != base + 0x2C75B0 || memcmp(*slot,paintHead,sizeof(paintHead))) return;
		g_worldNamesStockSlot = slot;
		g_worldNamesStockPaint = (WorldNamesStockPaintFn)*slot;
		// DrawPlayerLabel(self, pawn, alpha, allowOtherTeam): ret 12, verified
		// by the retail Paint call sites. Do not relax its friendly-team gate.
		static const uint8_t drawHead[] = {0x55,0x8B,0xEC,0x81,0xEC,0x8C,0x03,0x00,0x00};
		static const uint8_t drawRet[] = {0xC2,0x0C,0x00};
		if (!memcmp(base+0x2C5EA0,drawHead,sizeof(drawHead))
			&& !memcmp(base+0x2C6843,drawRet,sizeof(drawRet)))
			g_worldNamesStockDraw = (WorldNamesStockDrawFn)(base+0x2C5EA0);
	}
	if (!g_worldNamesStockSlot) return;
	if (wanted && *g_worldNamesStockSlot == (void*)g_worldNamesStockPaint)
		VtProtectWrite(g_worldNamesStockSlot,(void*)&Hooked_WorldNamesStockPaint,nullptr);
	else if (!wanted && *g_worldNamesStockSlot == (void*)&Hooked_WorldNamesStockPaint)
		VtProtectWrite(g_worldNamesStockSlot,(void*)g_worldNamesStockPaint,nullptr);
	const bool hookInstalled = *g_worldNamesStockSlot == (void*)&Hooked_WorldNamesStockPaint;
	g_worldNamesStockSuppress = hookInstalled && wanted && TeamWorldNamesReady();
	const int localTeam = g_dbgLocalTeam.load(std::memory_order_relaxed);
	g_worldNamesStockForce = hookInstalled && !g_worldNamesStockSuppress && NativeWorldNamesWanted() && g_worldNamesStockDraw
		&& (localTeam == 2 || localTeam == 1)
		&& g_engine && g_entlist && EngInGame() && !EngDrawingLoading() && !EngGameUiVisible()
		&& !g_hudPostMissionQuiet && !IdleSwapHudQuietActive()
		&& g_teamHudGatherPaintAt && GetTickCount() - g_teamHudGatherPaintAt <= 300u;
}




struct SurfFillBatchScope {
	~SurfFillBatchScope() { SurfFillFlush(); }
};
static thread_local bool g_skeetoPaintActive = false;
struct SkeetoPaintActiveScope {
	SkeetoPaintActiveScope() { g_skeetoPaintActive = true; }
	~SkeetoPaintActiveScope() { g_skeetoPaintActive = false; }
};
struct SktUiReloadNoticeScope {
	~SktUiReloadNoticeScope() { SktUiReloadNoticePaint(); }
};
bool g_sktUiReloadRequest = false;
bool g_sktUiVideoRequest = false;

// =============================================================================
// Hooked_EnginePaint — engine HUD draw hot path.
// O(1) Wanted() gates only. No Steam, disk, MessageBox, ClientCmd, SaveSettings.
// New HUD must join HudAnyCustomPaintWanted. Closed modules stay O(1) passthrough.
// =============================================================================
static void __fastcall Hooked_EnginePaint(void* ecx, void* edx, int mode) {
	// Display-mode/menu commands can synchronously re-enter Paint. Let the engine
	// paint, but do not consume Skeeto queues/reload phases or recursively draw.
	if (g_skeetoPaintActive) {
		SurfPaintDrawingScope* scope = g_surfPaintDrawingScope;
		const bool resume = scope && scope->active;
		if (scope) { scope->Suspend(); scope->active = false; }
		SurfFillFlush();
		SurfDrawColorInvalidate();
		if (g_origEnginePaint) g_origEnginePaint(ecx, edx, mode);
		SurfDrawColorInvalidate();
		if (scope) scope->active = resume;
		return;
	}
	SkeetoPaintActiveScope paintActive;
	PaintRenderProbeScope renderProbe;
	// Outlives both final rect submission and the reload notice destructor.
	SurfPaintDrawingScope surfDrawing;
	SurfFillBatchScope surfFillBatch;
	SktUiReloadNoticeScope sktUiReloadNotice;
	SurfDrawColorInvalidate();
	if (ecx) g_engineVgui = ecx;
	g_paintTid = GetCurrentThreadId();
	// Startup driver / explicit diagnostic: finishes even on the disconnected homepage.
	// Stable state is O(1); no per-frame module scanning or cache interface calls.
	CrashGuardGamePump();
	MemProbeGamePump();
	CacheOffloadGamePump(); // Disabled: no host, cache hooks, scans or engine queries.
	UiLanguagePump(); // Bounded startup detection; ready state is one bool check.
	PumpSkeetoOwnedConVars();
	AudioMixerSyncFromConVars();
	// Driver-only module must run before the in-game panel early return (chapter loading audio).
	const bool safeMusicMenu = g_menuVisible && !g_menuParked
		&& (g_menuPage == kMenuPageSafeMusic || g_menuPage == kMenuPageSafeMusicList);
	SafeMusicPaintPump(safeMusicMenu, g_gameL4d2Dir, g_paintConnected, g_soundStartHooked);
	SurfScreenPaintCacheScope screenSizeCacheScope;
	InstallMenuKeyEatOnce();
	InstallSoundVolumeInternalHook();
	InstallSoundStartVolumeHook();
	InstallGunfireVolumeHook();
	ClientUxBackItemsPump(); // Game-thread hook lifecycle, including UI-only Paint; off path is O(1).
	ClientUxHoldSemiPump();
	{
		static DWORD s_prevPaintAt = 0;
		const DWORD nowPaint = GetTickCount();
		const DWORD dt = s_prevPaintAt ? (nowPaint - s_prevPaintAt) : 0;
		s_prevPaintAt = nowPaint;
		g_paintLastDtMs.store(dt, std::memory_order_relaxed);
	}
	HudHideTick();
	WorldNamesStockPaintTick();
	// Chapter stats: park the stock transition-stats body before the original paint.
	ChapStatsNativeTick(ChapStatsQuietWanted());
	// MainUi owns only the disconnected homepage. Closed path is O(1); all
	// panel discovery / visibility writes stay on this known Paint thread.
	NativeUiPaintPump(mode, g_levelInitResetRequestedAt);
	PluginMenuPaintPump(mode); // Optional host: one idle atomic check, no background callbacks.
	MainUiBeforePaint(mode);
	EscUiBeforePaint(mode); // Independent in-game GameUI consumer; O(1) when disabled.
	MainUiHubPump(); // Driver: O(1) off; worker jobs contain copied data only.

	if (g_run.load(std::memory_order_relaxed))
		BotNameRuntimePump();
	else
		BotNameRuntimeStop();
	// Main-menu background pass is absent from the disabled hot path. The original
	// BIK-only panel is only hooked while the feature is actually enabled.
	const bool backgroundPaint = g_optBackgroundEngine
		&& g_backgroundCoreInitialized.load(std::memory_order_acquire)
		&& !g_backgroundShutdownPending.load(std::memory_order_acquire);
	if (backgroundPaint)
		BackgroundPaintBeforeOriginal(mode);
	MainUiPrepareLayer(); // After background preparation: both owners share its verified layer.
	int originalPaintMode = mode;
	const bool suppressStockTeamDuringIdleSwap = g_run.load(std::memory_order_relaxed)
		&& SkeetoFeaturesOn() && g_optTeamHud && HudHideOptions().team
		&& IdleSwapHudQuietActive()
		&& g_engine && EngInGame() && !EngDrawingLoading() && !EngGameUiVisible();
	if (suppressStockTeamDuringIdleSwap)
		originalPaintMode &= ~(kPaintUiPanels | kPaintInGamePanels);
	const bool stockHudAvatars = StockHudSteamAvatarBeforePaint((originalPaintMode & kPaintInGamePanels) != 0 && !SignalHudReplacingStock());
	// Never mask the engine's entire HUD on chapter boundaries.
	// Submit Skeeto rects queued before the engine paint, then drop the color
	// cache: EngineVGui::Paint replaces the surface color.
	SurfFillFlush();
	SurfDrawColorInvalidate();
	if (g_run.load(std::memory_order_relaxed)) {
		ListenLocalMeleeScriptTimingPump(); // Listen-host melee script cooldown; closed path is O(1).
	}
	renderProbe.OrigBegin();
	if (g_origEnginePaint)
		g_origEnginePaint(ecx, edx, originalPaintMode);
	if (stockHudAvatars) StockHudSteamAvatarAfterPaint();
	renderProbe.OrigEnd();
	SurfDrawColorInvalidate();
	surfDrawing.active = true;
	if (backgroundPaint)
		BackgroundPaintAfterOriginal();
	if (!g_run.load(std::memory_order_relaxed)) {
		return;
	}
	CrashMark(kBcPaint);
	PaintCacheLocalPawn();
	const bool playableWorld = g_paintInGame.load(std::memory_order_relaxed);
	const bool loadingWorld = g_paintLoading.load(std::memory_order_relaxed);
	PumpClientWorldExit(g_paintConnected.load(std::memory_order_relaxed), playableWorld,
		loadingWorld);
	// Retire the old generation before any module samples the new world.
	PumpGameThreadMapEnterReset();
	WeaponCapacityPump(playableWorld && !loadingWorld && g_ready.load(std::memory_order_acquire) && SkeetoFeaturesOn()
		&& ((!HudCustomHidden() && (g_optTeamHud || HudSuiteEnabled() || g_optAmmoHud || g_optAmmoHudSecClip || g_ammoGfxStyle != 0))
			|| g_overlayHudSettings.ammo.enabled || g_optClientLowAmmoSound
			|| g_optShotgunReloadPump || g_optShotgunReloadAuto));
	SiHealthHitArmTick(playableWorld && !loadingWorld);
	PumpBoundaryOverlayClear();
	CampaignOutlinePump(); // Native state owner: also release on UI-only/loading Paint.
	InteractScanPump();
	SupplyScanPump(); // Same thread. Off and idle are O(1); outlines share the campaign owner.
	AlarmCarGlowPump(); // SkeetoScript armed alarm-car outlines; closed path is O(1).
	ClientPerfPump(); // SkeetoScript client perf preset ConVars; throttled pin/restore.
	ListenLocalNoFallSync();
	MapHudMissionPump((g_optMapHud || SignalHudWanted() || TabBoardEnabled() || g_chapStatsSettings.enabled || EscUiWantsMapInfo()) && SkeetoFeaturesOn() && g_paintInGame.load(std::memory_order_relaxed) ? ReadMpGamemode() : nullptr);
	FastLoadGamePump(); // Main/Paint-only configuration; closed path is O(1).
	SiPresenceHudPumpReset();
	ThrowNoticeHudPump();
	FeedbackPickerPump();
	FeedbackPickerPreviewPump();
	MainUiQuickTestLoadoutPump();
	ViewModelGamePump();
	WModelScaleGamePump();
	LastMusicPaintPump(); // Driver-only: bounded roster sampling, no HUD or sound hook.
	const bool gameUiVisibleNow = EngGameUiVisible();
	g_paintGameUiVisible.store(gameUiVisibleNow, std::memory_order_relaxed);
	TankRockPathPump(playableWorld && !gameUiVisibleNow
		&& !g_paintLoading.load(std::memory_order_relaxed)
		&& !g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)
		&& !g_hudPostMissionQuiet && !g_optHideAllWorldHud && !g_optPauseSampling && SkeetoFeaturesOn(),
		g_campaignMapEpoch.load(std::memory_order_relaxed));
	// Leave cfg restoration after the load pump. Early view can show the
	// first Paint before the game actually releases the team.
	if (playableWorld && g_mapEnterCvarReapplyPending.load(std::memory_order_acquire)) {
		ClientUxApplyMapStableCvars();
		SktCvarFlushPins(false);
	}
	HitFeedbackPauseSamplingEdgePump();
	// Navigation owns no hook or timer; its closed path is one settings check.
	skeeto_nav::SetProgressEnabled(g_optRouteProgressHud && SkeetoFeaturesOn());
	skeeto_nav::SetBugScan(g_optLocalBug && ListenDetectHost() && SkeetoFeaturesOn() && !g_optPauseSampling,
		g_optLocalBugBox);
	if (skeeto_nav::Active() || g_optSupplyRadar) {
		skeeto_nav::SetPaused(g_optPauseSampling);
		skeeto_nav::Pump(g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn()
			&& g_paintInGame.load(std::memory_order_relaxed)
			&& !g_mapEnterGameThreadResetPending.load(std::memory_order_acquire),
			gameUiVisibleNow, g_menuVisible && !g_menuParked);
		if (skeeto_nav::ConsumeSettingsChanged()) {
			RequestDeferredSettingsSave(GetTickCount() + 400u);
		}
		// The native Survival.team_record alias maps to this shipped UI wave.
		// Consume once after the shared progress sample on the game/Paint thread.
		if (skeeto_nav::TakeProgressSound() && g_routeProgressSound
			&& !EngEmitLocalSfxBus("UI/Survival_TeamRec.wav", 1.f, SfxEmitBus::ClientUx))
			Log("campaign completion: local notification sound unavailable");
	}
	ListenSlots31ArmOnPaint();
	ListenPump();
	// Client QoL, own module: internal Wanted/gate keeps the disabled path O(1).
	IdleFlashlightPump();
	IdleViewRestorePump();
	IdlePersonRestorePump();
	TpsAimPaintPump(); // Shared CreateMove with FreeCam; cold path skips EngDrawingLoading.
	SceneViewPump(playableWorld && !loadingWorld && g_ready.load(std::memory_order_acquire) && SkeetoFeaturesOn());
	FreeCamPaintPump(); // Wanted() owns enable; off path is teardown-only (no scene probes).
	FpbPaintPump(); // Wanted() owns enable; off path is teardown-only.
	// Idle weapon-slot restore: no HUD, no scan. Must run before the in-game
	// panel early-out so close/leave-game can drop the snapshot. Closed path
	// is a few bool/atomic compares.
	IdleWepRestorePump();
	// 听声辨位：本模块既不画 HUD 也不扫描，但必须在关闭开关 / 策略关闭时还原引擎 cvar，
	// 所以挂不进 HudAnyCustomPaintWanted，按驱动型模块在 Paint 里无条件调用。稳态开销：
	// 关闭时几次比较；开启时每帧一次指针比较 + 每 250ms 一次读回自检（见 DspLockVerify）。
	DspLockPump();
	// Client view roll can be overwritten by FCVAR_REPLICATED updates after a
	// remote connection. Keep the disabled path O(1); while enabled, verify at
	// 1 Hz and write only when the client-side value actually changed.
	ClientUxViewRollPump();
	// Infected corpse dissolve creates client entities and must release them when
	// the switch closes or the player leaves the map. It is not a HUD, so it
	// cannot join HudAnyCustomPaintWanted. Closed path is a few bool checks.
	// Pump runs after PumpGameThreadFeedback so death-armed CI Trace can
	// DissCiHurtNote before matching (one-shot kills otherwise miss).
	if (g_needDefaultMenuBind)
		EnsureDefaultMenuBind();
	InputFocusTick();
	FeedbackCatalogPump();
	ReachAnimRefreshSuppress();
	ReloadOverlayRefreshXhairSuppress();
	CfXhairStatePump();
	XhairTick();
	// Let XhairTick perform any existing synchronous UI-thread initialization
	// before the overlay-only path starts that shared thread asynchronously.
	HudLayerTick();
	const bool hudOverlayFrame = HudOverlayFrameActive();
	// Must run even when custom HUD Wanted() is false: closing killfeed / leaving a
	// map has to restore HudPZDamageRecord and the death-record cvars.
	KillFeedRecordTick();
	// Both O(1) when off; the kb-list pump must also run on the main menu.
	KbListSectionTick();
	TabBoardTick();
	// O(1) when off; keeps the snapshot across the not-in-game level change.
	ChapStatsTick();
	// Driver: auto monitoring must also work with the memory HUD hidden.
	MemoryHudTick();
	TickPurePolicy(g_paintConnected.load(std::memory_order_relaxed),
		g_paintInGame.load(std::memory_order_relaxed));
	if (SpotlightVisionNeedsTick())
		SpotlightVisionTick();
	// L4D2 may pass combined bits (UI|INGAME). Exact `==` would skip HUD/xhair.
	// Menu paints take this return. The reload pump and the screen-size watcher
	// both stay in front of it: a display-mode reset has to be queued here, and
	// a real resolution change still has to rebuild fonts before the next HUD paint.
	SktUiPumpReload();
	SktUiWatchScreen();
	MainUiAfterPaint(mode); // Also handles UI-only Paint with its own Surface context.
	EscUiAfterPaint(mode);
	// Chapter stats snapshot: must also draw in UI-only paints of the level change.
	ChapStatsTransitionPaint((mode & kPaintUiPanels) != 0, (mode & kPaintInGamePanels) != 0);
	// UI-only Paint calls can be interleaved with game-panel paints. Keep the
	// last overlay snapshot on those calls instead of publishing a blank frame.
	// Homepage / ESC / menu dirty edges often land on UI-only paints — commit here
	// so a quit before the next in-game Paint cannot drop debounced settings.
	if ((mode & kPaintInGamePanels) == 0) {
		PumpDeferredSettings();
		return;
	}
	if (hudOverlayFrame) {
		HudLayerBeginFrame(HudMenuPage(kMenuPageOverlayAmmo),
			HudMenuPage(kMenuPageOverlayReload), HudMenuPage(kMenuPageOverlayFireGate));
	}
	HudRefreshResolutionScale();
	if (playableWorld && !g_optPauseSampling) SiHealthSampleMeleeWindow();
	RefreshLocalUserId();
	// Same game-thread Surface path as the menu. Do NOT hook PaintTraverseEx
	// (that VMT slot crashed on MinGW before the first paint log flushed).
	const bool gameUiVisible = g_paintGameUiVisible.load(std::memory_order_relaxed);
	if (!g_hudPostMissionQuiet && !gameUiVisible && !g_xhairSettings.hideAll && !SkeetoXhairSuppressed()) {
		SurfDrawTexXhair();
		SurfDrawTpsAimCenter();
		SurfDrawThirdPersonAimMarker();
	}
	// CF 动态准星沿用旧版独立 Surf 绘制路径，内部自带完整门控（g_optCfXhair 等），
	// 并在通过门控后自行发布近战观察就绪标志，无需再单独调用 PublishWanted。
	CfXhairPaint();
	// Static xhair is Win32 layered overlay (UI thread), not HUD bake. During a
	// chapter transition the overlay is also suppressed by XhairTick below.
	if (!g_hudPostMissionQuiet && !gameUiVisible && HudAnyCustomPaintWanted()) {
		g_hudMatCreatesThisPaint = 0;
		g_hudMatTouchedThisPaint = false;
		if (playableWorld && !g_optPauseSampling && TeamHudEntityPaintWanted())
			TeamHudGather();
		// Keep module isolation explicit in the shared Paint block. Each module
		// still owns its defensive checks; these outer gates avoid invoking every
		// disabled HUD merely because one unrelated feature needs Paint work.
		if (SurvivorGlowWanted() || g_survivorGlowVtable || g_origSurvivorGetGlowColor)
			SurvivorGlowTick();
		const bool customHudVisible = !HudCustomHidden();
		const bool worldHudVisible = !g_optHideAllWorldHud && !g_optPauseSampling;
		const bool scoreHudLayoutPreview = HudMenuPage(kMenuPageChapStatsScoreHud);
		const bool tabBoardVisible = customHudVisible && (TabBoardShowing()
			|| HudMenuPage(kMenuPageTabBoard) || HudMenuPage(kMenuPageTabBoardStyle));
		// The large chapter/TAB panels otherwise cover smaller HUD previews while
		// adjusting the score HUD. Put those panels behind their peers only on this
		// settings page; normal gameplay keeps its existing draw order.
		if (scoreHudLayoutPreview && customHudVisible) {
			if (ChapStatsLiveWanted()) ChapStatsPaint(false);
			if (tabBoardVisible) TabBoardPaint();
		}
		if ((customHudVisible || worldHudVisible || skeeto_nav::Editing() || skeeto_nav::RadarEditing())
			&& skeeto_nav::PresentationActive() && MenuEnsureSurf()) {
			SurfFillFlush();
			SurfDrawColorInvalidate();
			skeeto_nav::Paint(customHudVisible || skeeto_nav::MinimapEditing(), worldHudVisible,
				customHudVisible && g_optSupplyRadar);
			SurfDrawColorInvalidate();
		}
		if (customHudVisible && HudWantsDraw(g_optElim, 5)) ElimPaintHud();
		if (customHudVisible && HudWantsDraw(g_optClock, kMenuPageWorldClock)) ClockPaintHud();
		const bool signal = customHudVisible && playableWorld && SignalHudBegin();
		const bool netGraph = customHudVisible && HudWantsDraw(g_optNetGraphHud, kMenuPageNetGraphHud);
		if (netGraph || (signal && SignalEnabled(SigNetwork))) NetGraphHudSample();
		if (netGraph) NetGraphHudPaint();
		if (customHudVisible && HudWantsDraw(g_optMemoryHud, kMenuPageMemoryHud)) MemoryHudPaint();
		if (customHudVisible && CacheOffloadHudWanted()) CacheOffloadHudPaint();
		if (customHudVisible) SiPresenceHudPaint(kMenuPageSiPresenceHud, kMenuPageBossPresenceHud, signal);
		if (signal) SignalHudPaint();
		if (customHudVisible && HudWantsDraw(g_optSpeed, 13)) SpeedPaintHud();
		if (customHudVisible && HudWantsDraw(g_optTimer, 14)) TimerPaintHud();
		if (customHudVisible && (HudWantsDraw(g_optFinaleRescueHud, 32) || FinaleRescueHudIsLive())) FinaleRescueHudPaint();
		if (customHudVisible && HudWantsDraw(TankNoticeTankEnabled() || TankNoticeHordeEnabled(), kMenuPageTankSpawnNotice))
			TankSpawnNoticePaint();
		if (customHudVisible && (HudMenuPage(kMenuPageTankRockNotice)
			|| HudLayoutPeer(g_optTankRockNotice, kMenuPageTankRockNotice)
			|| (g_optTankRockNotice && TankRockNoticeAnyLive())))
			TankRockNoticePaint();
		if (customHudVisible && (g_optThrowNoticeHud || (g_menuVisible && g_menuPage == kMenuPageThrowNoticeHud)))
			ThrowNoticeHudPaint();
		if (customHudVisible && HudWantsDraw(g_optVoiceHud, kMenuPageVoiceHud))
			VoiceHudPaint();
		if (customHudVisible && HudWantsDraw(g_optUpgradeAmmoHud, kMenuPageUpgradeAmmoHud))
			UpgradeAmmoHudPaint();
		if (customHudVisible && HudWantsDraw(g_optBwSelfHud, kMenuPageBwSelfHud))
			BwSelfHudPaint();
		if (customHudVisible && HudWantsDraw(g_optKillFeed, kMenuPageKillFeed))
			KillFeedPaint();
		if (customHudVisible && (HudWantsDraw(g_optMateLastLife, kMenuPageMateLast)
			|| HudWantsDraw(g_optMateLowHp, kMenuPageMateLow)
			|| HudWantsDraw(g_optMateSave, kMenuPageMateSave)))
			MateAlertPaint();
		if (customHudVisible && (HudWantsDraw(g_optWitchStartleHud, kMenuPageWitchStartleHud)
			|| (g_optWitchStartleHud && g_witchStartleUntil)))
			WitchStartleHudPaint();
		if (customHudVisible && HudWantsDraw(LaserRoundNoticeEnabled(), kMenuPageLaserRoundNotice))
			LaserRoundNoticePaint(kMenuPageLaserRoundNotice);
		if (customHudVisible && HudWantsDraw(g_optSupplyScanHud, kMenuPageSupplyScanHud))
			SupplyScanHudPaint();
		if (customHudVisible && HudWantsDraw(g_optDirectorPhaseHud, kMenuPageDirectorPhaseHud)) DirectorPhaseHudPaint();
		if (customHudVisible && HudWantsDraw(g_optRouteProgressHud, kMenuPageRouteProgressHud)) RouteProgressHudPaint();
		if (customHudVisible && (g_optKillStreakHud || g_killStreakShowUntil || HudMenuPage(kMenuPageKillStreakHud)))
			KillStreakHudPaint();
		if (customHudVisible && HudWantsDraw(g_optMapHud, 22)) MapHudPaintHud();
		if (customHudVisible && HudWantsDraw(g_optTeamHud, 15)) TeamHudPaintHud();
		if (worldHudVisible && !g_worldHudRealism
			&& (HudWantsDraw(g_optTeamWorldHud, kMenuPageWorldHud) || TeamWorldNamesWanted()))
			TeamWorldHudPaint();
		if (worldHudVisible) WorldNoticePaint();
		if (customHudVisible && HudWantsDraw(g_capHudSettings.enabled, 23)) CapHudPaint();
		if (customHudVisible && HudWantsDraw(g_optReviveHud, 24)) ReviveHudPaint();
		if (customHudVisible && HudWantsDraw(g_optTankTargetHud, kMenuPageTankTargetHud)) TankTargetHudPaint();
		if (customHudVisible && HudWantsDraw(g_optDamageSourceHud, kMenuPageDamageSourceHud)) DamageSourceHudPaint();
		if (customHudVisible && HudWantsDraw(g_optFriendlyFireHud, kMenuPageFriendlyFireHud)) FriendlyFireHudPaint();
		if (customHudVisible && HudWantsDraw(g_optSiAggroHud, kMenuPageSiAggroHud)) SiAggroHudPaint();
		if (customHudVisible && HudWantsDraw(g_optWitchRageHud, kMenuPageWitchRageHud)) WitchRageHudPaint();
		if (customHudVisible && HudWantsDraw(g_optWitchHpHud, kMenuPageWitchHpHud)) WitchHpHudPaint();
		if (customHudVisible && HudWantsDraw(g_optBossDmgBoardHud, kMenuPageBossDmgBoardHud)) BossDmgBoardPaint();
		if (customHudVisible && HudWantsDraw(g_optIgniteHud, kMenuPageIgniteHud)) IgniteHudPaint();
		if (customHudVisible && HudWantsDraw(g_optInteractHud, kMenuPageInteractHud)) InteractHudPaint();
		if (customHudVisible && HudWantsDraw(g_optAdrenHud, 27)) AdrenHudPaint();
		if (customHudVisible && HudWantsDraw(g_optShoveHud, 28)) ShoveHudPaint();
		if (customHudVisible && HudWantsDraw(g_optFireGateHud, 29)) FireGateHudPaint();
		if (customHudVisible && HudWantsDraw(g_optHazMolotov || g_optHazBileJar || g_optHazSpitter, 30)) HazHudPaint();
		if (customHudVisible && (g_optAmmoHud || g_optAmmoHudSecClip || HudMenuPage(21)
			|| (HudLayoutSubPage() && (g_optAmmoHud || g_optAmmoHudSecClip))))
			AmmoHudPaintHud();
		if (customHudVisible && (g_ammoGfxStyle != 0 || HudMenuPage(kMenuPageAmmoGfxHud)))
			AmmoGfxHudPaint();
		if (customHudVisible && hudOverlayFrame) {
			HudOverlayAmmoArcPaint();
			HudOverlayReloadRingPaint();
			HudOverlayFireGatePaint();
		}
		if (customHudVisible && HudWantsDraw(g_optItemHud, kMenuPageItemHud)) ItemHudPaint();
	if (g_optClientSilentSi) SilentSiTick();
	if (customHudVisible && ((g_optClientSilentSi && (g_optClientSiSpawnHud || g_optClientSiProximityHud))
		|| HudMenuPage(kMenuPageSiWarningHud)))
		SilentSiWarningHudPaint();
		if (customHudVisible && (g_optClientTongueCutHud || HudMenuPage(kMenuPageTongueCutHud)))
			TongueCutHudPaint();
		if (g_optClientLowAmmoSound || g_optClientEmptyMagSound || g_optClientShellImpact || g_optGunReverb || g_optGunFeel)
			ClientUxLowAmmoPaintTick();
		if (ClientUxDelayedSfxPending()) ClientUxPumpDelayedSfx();
		if (g_optClientLowHealthCue) ClientUxHealthCuePaintTick();
		if (ScriptExtrasActive()) ScriptExtrasPaint();
		HitFeedbackBloodSplatPaint();
		if (ClientUxScreenFadePending()) ClientUxPaintScreenFade();
		if (customHudVisible && HudWantsDraw(g_optCustomDirectorHud, 17)) DirectorHudPaint();
		if (customHudVisible && HudWantsDraw(g_optLocalDirector, kMenuPageLocalDirector))
			ListenDirectorPanelPaint();
		if (skeeto_nav::BugBoxesWanted() && !g_optPauseSampling && MenuEnsureSurf()) {
			SurfFillFlush();
			SurfDrawColorInvalidate();
			skeeto_nav::PaintBug();
			SurfDrawColorInvalidate();
		}
		// Throw-landing prediction (Trace) and the acid scan are paused with the HUDs.
		if (g_optClientThrowLand && !g_optPauseSampling && (worldHudVisible || HazHudThrowNotifyWanted()))
			ClientUxPaintThrowLand();
		if (AcidOutlineWanted() && !g_optPauseSampling) ClientUxAcidOutlineScanTick();
		if (worldHudVisible && AcidOutlineWanted()) ClientUxAcidOutlinePaint();
		// Dissolve reuses the no-corpse hide list/pulse; early-out inside is O(1).
		if (g_optClientNoCorpseSi || g_optClientNoCorpseCi || DissAnyWanted())
			ClientUxPaintNoCorpse();
		if (g_optLocalCharChange) {
			LocalPlayPumpCharacterCommand();
			LocalPlayTickCharPersist();
		}
		if (worldHudVisible && (g_optClientInfectedHp || (g_hpTipUntil && g_hpTipLine[0]))) SiHealthInfectedHpPaint();
		if (worldHudVisible && (g_optStaggerHud || StaggerHudHasTarget())) StaggerHudPaint();
		if (worldHudVisible && TankRockPathEnabled()) TankRockPathPaint();
		if (worldHudVisible && g_optWorldTankPredict) WorldTankPredictPaint();
		else if (g_wtpSlotCount > 0) WorldTankPredictClear();
		if (worldHudVisible && (g_optClientDmgNum || g_optWorldFriendlyFireDmgNum || ClientDmgNumHasActiveSlots()))
			ClientUxPaintDmgNums();
		if (DamageKillHudWanted() || (customHudVisible && HudMenuPage(kMenuPageDamageKillHud)))
			DamageKillHudPaint(worldHudVisible, customHudVisible);
		// Text-only and unrelated HUD modules must not inherit material-cache work.
		// Validate only after this Paint actually requested a cached material.
		// Chapter stats (held key / settings preview), then the TAB board on top.
		if (customHudVisible || stockHudAvatars)
			ChapStatsAvatarPrefetch(customHudVisible, stockHudAvatars);
		if (customHudVisible && ChapStatsLiveWanted() && !scoreHudLayoutPreview)
			ChapStatsPaint(false);
		// TAB board last so it sits above every other Skeeto HUD while held.
		if (tabBoardVisible && !scoreHudLayoutPreview)
			TabBoardPaint();
		// Keep the score HUD above its peers on the layout page so its moving
		// preview remains visible even when another HUD uses the same screen area.
		if (scoreHudLayoutPreview || g_chapStatsSettings.scoreHud) ChapStatsScoreHudPaint();
		if (g_hudMatTouchedThisPaint)
			SurfHudMatHealthTick();
	} else if (g_hudPostMissionQuiet && !gameUiVisible && !HudCustomHidden()
		&& TabBoardShowing()) {
		// Round end / finale / map-enter settle: the moment players want the board.
		// Text, fills and cached Steam avatars only; no HUD material icons here.
		// (The chapter stats snapshot already drew in ChapStatsTransitionPaint.)
		TabBoardPaint(true);
	} else if (stockHudAvatars && !gameUiVisible) {
		ChapStatsAvatarPrefetch(false, true);
	}
	// Rainie can start on mission_lost, which intentionally silences other HUDs.
	// This short text notice owns its gate and must also draw during that quiet.
	if (!gameUiVisible && !HudCustomHidden() && LastMusicNoticeWanted()) LastMusicNoticePaint();
	MenuPollPaintKeys();
	MenuTick();
	MenuPaintEngine();
	GameEventsSyncListenDamage();
	// After HUD paint: FSN (and L4N's datacache walk) has already returned this frame.
	if (playableWorld && !g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)
		&& !g_hudPostMissionQuiet) {
		// Paused: the pump itself drops queued work and lets a live overlay expire.
		HitFeedbackPaintPump();
		if (!g_optPauseSampling) {
			WorldNoticeSampleJockeyHeight();
			// Own Tank/Witch damage from local checkpoint fields (Paint thread, O(1) closed).
			SiHealthCheckpointDmgPaintPump();
			ElimCkptPaintPump();
			ChapStatsCkptPaintPump();
		}
	}
	CfFeedbackPaint(); // Process shared host damage/HP jobs before the CF death batch.
	// After CI Trace notes: dissolve match uses DissCiHurtNote from this Paint.
	ClientUxDissolvePump();
	// Driver: not a Wanted() HUD — must run while option is on (and clear on leave).
	// Closed path is a few bool/tick compares. Throttled cl_destroy_ragdolls only.
	ClientUxDissolveRagCleanPump();
	// NoCorpse death-armed destroy: same Unrestricted fire, finite pulses only.
	ClientUxNoCorpseDestroyPump();
	// 红点局：扫描独立于绘制门控，只开这一项时也会检查；关闭时不进入。
	// Event 只发布命令；Paint 做有预算的检查。绘制走下方 customHudVisible + HudWantsDraw。
	LaserRoundNoticeTick(); // O(1) closed gate; cleans chapter state on disconnect/off.
	// One deferred cleanup after the original game/L4N paint and our HUD batches.
	// Only the enabled automatic monitor or an explicit manual request can run it.
	SurfFillFlush();
	if (hudOverlayFrame) {
		const bool allowOverlay = g_run.load(std::memory_order_relaxed)
			&& SkeetoFeaturesOn() && !g_hudPostMissionQuiet
			&& !HudCustomHidden()
			&& g_paintInGame.load(std::memory_order_relaxed)
			&& !g_paintGameUiVisible.load(std::memory_order_relaxed);
		HudOverlayFrameCommit(allowOverlay);
	}
	MemoryDatacachePump();
	// In-game Paint: commit after HUD batches (same thread, atomic file replace).
	PumpDeferredSettings();
}

static void __fastcall Hooked_BackgroundEarlyEnginePaint(void* ecx, void* edx, int mode) {
	// Existing startup bridge: background and display-only homepage consumers.
	// Other features and homepage input still wait for full initialization.
	if (g_enginePaintFullReady.load(std::memory_order_acquire)) {
		Hooked_EnginePaint(ecx, edx, mode);
		return;
	}
	if (ecx) g_engineVgui = ecx;
	g_paintTid = GetCurrentThreadId();
	const bool backgroundPaint = g_optBackgroundEngine
		&& g_backgroundCoreInitialized.load(std::memory_order_acquire)
		&& !g_backgroundShutdownPending.load(std::memory_order_acquire);
	PumpSkeetoOwnedConVars();
	AudioMixerSyncFromConVars();
	NativeUiPaintPump(mode, g_levelInitResetRequestedAt);
	const bool homepagePaint=g_optMainMenuUi||g_mainUiBackgroundOnly.load(std::memory_order_relaxed);
	if(homepagePaint){MainUiBeforePaint(mode);g_mainUiInputReady.store(false,std::memory_order_release);}
	if (backgroundPaint||homepagePaint)
		BackgroundPaintBeforeOriginal(mode);
	if(homepagePaint)MainUiPrepareLayer();
	if (g_backgroundEarlyOrigPaint)
		g_backgroundEarlyOrigPaint(ecx, edx, mode);
	if (backgroundPaint)
		BackgroundPaintAfterOriginal();
	if(homepagePaint)MainUiPaintStartup(mode);
	// Early homepage path never reaches full Hooked_EnginePaint until core is ready.
	PumpDeferredSettings();
}

static void EnsureClientLevelHooks() {
	if (!g_run.load(std::memory_order_relaxed)) return;
	EnsureServerGameHooks();
	if (!g_hookLevelInitPre)
		g_hookLevelInitPre = (void*)&Hooked_LevelInitPreEntity;
	if (!g_hookEnginePaint)
		g_hookEnginePaint = (void*)&Hooked_EnginePaint;

	void* bc = GetIface("client.dll", "VClient016");
	if (!bc) return;
	g_baseClient = bc;
	void** vt = *(void***)bc;
	if (!vt) return;

	if (vt[4] != g_hookLevelInitPre) {
		void* prev = nullptr;
		if (VtProtectWrite(&vt[4], g_hookLevelInitPre, &prev)) {
			if (prev != (void*)g_origLevelInitPre)
				g_origLevelInitPre = (LevelInitPreFn)prev;
			if (!g_levelInitHookLogged) {
				g_levelInitHookLogged = true;
				Log("LevelInitPreEntity hooked (VMT[4]) orig=%p", (void*)g_origLevelInitPre);
			}
		}
	}

	if (!g_engineVgui)
		g_engineVgui = GetIface("engine.dll", "VEngineVGui001");
	if (g_engineVgui && IfaceAlive(g_engineVgui)) {
		void** evt = *(void***)g_engineVgui;
		if (g_backgroundEarlyPaintHooked) {
			// Do not replace the early bridge. Necola may already wrap it and keep
			// it as its original Paint target; promoting the bridge in place keeps
			// both hooks in a stable chain regardless of which worker initialized
			// first.
			g_origEnginePaint = g_backgroundEarlyOrigPaint;
			g_enginePaintFullReady.store(true, std::memory_order_release);
			if (!g_enginePaintHookLogged) {
				g_enginePaintHookLogged = true;
				Log("EngineVGui::Paint early bridge promoted in place current=%p orig=%p",
					evt ? evt[kVmtEngineVGuiPaint] : nullptr,
					(void*)g_backgroundEarlyOrigPaint);
			}
			return;
		}
		if (evt && evt[kVmtEngineVGuiPaint] != g_hookEnginePaint) {
			void* prev = nullptr;
			if (VtProtectWrite(&evt[kVmtEngineVGuiPaint], g_hookEnginePaint, &prev)) {
				if (prev != (void*)g_origEnginePaint)
					g_origEnginePaint = (EnginePaintFn)prev;
				g_enginePaintFullReady.store(true, std::memory_order_release);
				if (!g_enginePaintHookLogged) {
					g_enginePaintHookLogged = true;
					Log("EngineVGui::Paint hooked (VMT[%d]) orig=%p", kVmtEngineVGuiPaint, (void*)g_origEnginePaint);
				}
			}
		}
	}
}

static bool InstallBackgroundEarlyPaintHook() {
	if ((!g_optBackgroundEngine&&!g_optMainMenuUi&&!g_mainUiBackgroundOnly.load(std::memory_order_relaxed)) || g_enginePaintHookLogged) return false;
	if (!g_engineVgui)
		g_engineVgui = GetIface("engine.dll", "VEngineVGui001");
	if (!g_engineVgui || !IfaceAlive(g_engineVgui)) return false;
	void** vt = *(void***)g_engineVgui;
	if (!vt) return false;
	if (vt[kVmtEngineVGuiPaint] == (void*)&Hooked_BackgroundEarlyEnginePaint) {
		g_backgroundEarlyPaintHooked = true;
		return true;
	}
	if (vt[kVmtEngineVGuiPaint] == (void*)&Hooked_EnginePaint) return true;
	void* prev = nullptr;
	if (!VtProtectWrite(&vt[kVmtEngineVGuiPaint],
		(void*)&Hooked_BackgroundEarlyEnginePaint, &prev))
		return false;
	g_backgroundEarlyOrigPaint = (EnginePaintFn)prev;
	g_origEnginePaint = g_backgroundEarlyOrigPaint;
	g_backgroundEarlyPaintHooked = true;
	Log("background: early EngineVGui::Paint bridge installed orig=%p", prev);
	return true;
}


int g_menuOx = 10;
int g_menuOy = 10;

HWND FindGameWindow() {
	HWND w = FindWindowA("Valve001", nullptr);
	if (w && IsWindow(w))
		return w;
	return nullptr;
}

static bool HwndIsGameOwned(HWND w) {
	if (!w || !g_gameHwnd || !IsWindow(g_gameHwnd))
		return false;
	if (w == g_gameHwnd)
		return true;
	return IsChild(g_gameHwnd, w) != FALSE;
}

static void HwndClassShort(HWND w, char* out, int cap) {
	if (!out || cap < 5)
		return;
	out[0] = 0;
	if (!w) {
		strncpy(out, "null", cap - 1);
		out[cap - 1] = 0;
		return;
	}
	if (!GetClassNameA(w, out, cap) || !out[0])
		strncpy(out, "?", cap - 1);
	out[cap - 1] = 0;
}

static bool InputFocusSample(HWND* fg, HWND* focus, HWND* cap) {
	if (fg) *fg = GetForegroundWindow();
	if (focus) *focus = nullptr;
	if (cap) *cap = nullptr;
	HWND game = g_gameHwnd;
	if (!game)
		game = FindGameWindow();
	if (!game)
		return false;
	DWORD tid = GetWindowThreadProcessId(game, nullptr);
	if (!tid)
		return false;
	GUITHREADINFO gi{};
	gi.cbSize = sizeof(gi);
	if (!GetGUIThreadInfo(tid, &gi))
		return false;
	if (focus) *focus = gi.hwndFocus;
	if (cap) *cap = gi.hwndCapture;
	return true;
}

// Focus restore: do not ClientCmd +/-attack or +/-forward here to "unstick" keys.
// That races the real key stream (historical match for alive-LMB-dead / spec-LMB-live).
// Not a project-wide ban on ClientCmd(+/-attack): other features may use it with
// explicit reset + real-machine checks. Keyboard/mouse glitches were fixed; do not
// treat that history as a hard veto on unrelated input work.
static void InputFocusTick() {
	static DWORD s_last = 0;
	const DWORD now = GetTickCount();
	if (s_last && now - s_last < 100)
		return;
	s_last = now;
	if (!g_gameHwnd)
		g_gameHwnd = FindGameWindow();
	HWND fg = nullptr, focus = nullptr, cap = nullptr;
	const bool gotGui = InputFocusSample(&fg, &focus, &cap);
	const bool fgGame = HwndIsGameOwned(fg);
	const bool focusGame = HwndIsGameOwned(focus);
	// Foreground == Valve001 is not enough: an invisible MessageBox can steal
	// hwndFocus while GetForegroundWindow still returns the game.
	const bool ours = fgGame && (!gotGui || !focus || focusGame);

	static bool s_init = false;
	static bool s_ours = true;
	if (!s_init) {
		s_init = true;
		s_ours = ours;
		return;
	}
	if (ours == s_ours)
		return;
	char fgc[64]{}, foc[64]{}, capc[64]{};
	HwndClassShort(fg, fgc, 64);
	HwndClassShort(focus, foc, 64);
	HwndClassShort(cap, capc, 64);
	if (!ours) {
		g_focusLeftAt = GetTickCount();
		s_ours = false;
		Log("input-focus left fg=%s focus=%s cap=%s", fgc, foc, capc);
		return;
	}
	s_ours = true;
	const DWORD leftMs = g_focusLeftAt ? (GetTickCount() - g_focusLeftAt) : 0;
	const bool ingame = g_paintInGame.load(std::memory_order_relaxed);
	if (!ingame) {
		Log("input-focus restore fg=%s focus=%s cap=%s (not in-game)", fgc, foc, capc);
		return;
	}
	if (leftMs < 200) {
		Log("input-focus restore skip (left %lums < 200) fg=%s focus=%s",
			(unsigned long)leftMs, fgc, foc);
		return;
	}
	Log("input-focus restore fg=%s focus=%s cap=%s left=%lums (no unstick)",
		fgc, foc, capc, (unsigned long)leftMs);
}




// Parry cues. Loose files plus mounted GAME/VPK. Scan on the menu key and, for
// random mode, once before the first play. Not on every parry.
static constexpr int kParrySoundMax = 64;
static char g_parrySoundList[kParrySoundMax][96]{};
int g_parrySoundCount = 0;

static void ParrySoundAddFile(const char* filename, void*) {
	if (!filename || !filename[0] || g_parrySoundCount >= kParrySoundMax) return;
	const char* base = filename;
	for (const char* p = filename; *p; ++p)
		if (*p == '/' || *p == '\\') base = p + 1;
	const size_t n = strlen(base);
	if (n < 5 || n > 80 || strpbrk(base, "\";\r\n")) return;
	if (_stricmp(base + n - 4, ".wav") != 0 && _stricmp(base + n - 4, ".mp3") != 0) return;
	char path[96]{};
	snprintf(path, sizeof(path), "skeeto/parry/%s", base);
	for (int i = 0; i < g_parrySoundCount; ++i)
		if (!_stricmp(g_parrySoundList[i], path)) return;
	strncpy(g_parrySoundList[g_parrySoundCount], path, 95);
	g_parrySoundList[g_parrySoundCount][95] = 0;
	++g_parrySoundCount;
}

static void ParrySoundScanGlob(const char* pattern) {
	if (!g_gameL4d2Dir[0] || !pattern) return;
	char pat[MAX_PATH]{};
	snprintf(pat, sizeof(pat), "%s\\%s", g_gameL4d2Dir, pattern);
	for (char* p = pat; *p; ++p)
		if (*p == '/') *p = '\\';
	WIN32_FIND_DATAA fd{};
	HANDLE h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			ParrySoundAddFile(fd.cFileName, nullptr);
	} while (FindNextFileA(h, &fd));
	FindClose(h);
}

void ParrySoundRefreshList() {
	g_parrySoundCount = 0;
	g_parrySoundScanned = true;
	ParrySoundScanGlob("sound\\skeeto\\parry\\*.wav");
	ParrySoundScanGlob("sound\\skeeto\\parry\\*.mp3");
	DlcForEachGameGlob("sound/skeeto/parry/*.wav", &ParrySoundAddFile, nullptr);
	DlcForEachGameGlob("sound/skeeto/parry/*.mp3", &ParrySoundAddFile, nullptr);
	Log("parry sound list n=%d", g_parrySoundCount);
}

const char* ParrySoundDisplayName() {
	const char* p = strrchr(g_parrySoundSelected, '/');
	return (p && p[1]) ? p + 1 : g_parrySoundSelected;
}

void ParrySoundCycle() {
	ParrySoundRefreshList();
	if (g_parrySoundCount <= 0) {
		g_parrySoundSelected[0] = 0;
		return;
	}
	if (!g_parrySoundSelected[0]) {
		strncpy(g_parrySoundSelected, g_parrySoundList[0], sizeof(g_parrySoundSelected) - 1);
		g_parrySoundSelected[sizeof(g_parrySoundSelected) - 1] = 0;
		return;
	}
	int idx = -1;
	for (int i = 0; i < g_parrySoundCount; ++i)
		if (!_stricmp(g_parrySoundList[i], g_parrySoundSelected)) { idx = i; break; }
	if (idx < 0 || idx + 1 >= g_parrySoundCount) {
		g_parrySoundSelected[0] = 0;
		return;
	}
	strncpy(g_parrySoundSelected, g_parrySoundList[idx + 1], sizeof(g_parrySoundSelected) - 1);
	g_parrySoundSelected[sizeof(g_parrySoundSelected) - 1] = 0;
}

const char* ParrySoundSample() {
	if (g_parrySoundSelected[0]) return g_parrySoundSelected;
	if (!g_parrySoundScanned) ParrySoundRefreshList();
	if (g_parrySoundCount <= 0) return nullptr;
	static unsigned s_rng = 0x27BB2EE6u;
	static int s_last = -1;
	s_rng = s_rng * 1664525u + 1013904223u;
	int pick = (int)((s_rng >> 16) % (unsigned)g_parrySoundCount);
	if (g_parrySoundCount > 1 && pick == s_last) pick = (pick + 1) % g_parrySoundCount;
	s_last = pick;
	return g_parrySoundList[pick];
}

// Engine HUD texture crosshair. Does not touch itempickup.res / r_screenoverlay.
// Material list + refresh: skeeto_surf_helpers.cpp (skeeto_tex_xhair_externs.h).
int g_texXhairId = -1;
char g_texXhairBound[80]{};
int g_texXhairW = 0;
int g_texXhairH = 0;
int g_texXhairProbeMisses = 0;
DWORD g_texXhairProbeAt = 0;
int g_texXhairRecoveryCount = 0;
char g_texXhairRecoveryBlockedMat[80]{};
DWORD g_texXhairCreateRetryAt = 0;
int g_texXhairCreateFailures = 0;
// -----------------------------------------------------------------------------
// Skeeto Background Engine render bridge
// Source filesystem/decode live in skeeto_background.cpp. This bridge is the
// only code touching VGUI/Surface and therefore stays on EngineVGui::Paint.
// -----------------------------------------------------------------------------
bool g_backgroundWasMenuActive = false;
static int g_backgroundTextureId = -1;
static int g_backgroundTextureW = 0;
static int g_backgroundTextureH = 0;
static unsigned int g_backgroundTextureSerial = 0;
using BackgroundGameUiPaintFn = void(__thiscall*)(void*);
static BackgroundGameUiPaintFn g_backgroundOrigGameUiPaint = nullptr;
static void** g_backgroundGameUiPaintSlot = nullptr;
static HMODULE g_backgroundGameUiModule = nullptr;
bool g_backgroundGameUiHooked = false;
static DWORD g_backgroundGameUiRetryAt = 0;
static bool g_backgroundReplaceArmed = false;
static bool g_backgroundReplacedThisPaint = false;
static bool g_backgroundReplaceLogged = false;
static bool g_backgroundMissLogged = false;
static int g_backgroundScreenW = 0, g_backgroundScreenH = 0;
static int g_backgroundScreenX = 0, g_backgroundScreenY = 0;
static int g_backgroundDrawX0 = 0, g_backgroundDrawY0 = 0;
static int g_backgroundDrawX1 = 0, g_backgroundDrawY1 = 0;
static float g_backgroundDrawU0 = 0.f, g_backgroundDrawV0 = 0.f;
static float g_backgroundDrawU1 = 1.f, g_backgroundDrawV1 = 1.f;
static bool g_backgroundDrawBlack = false;
// L4D2's shipped VBik001 uses CUtlLinkedList's 16-bit material handle.  Keep
// this exact ABI: a failed CreateMaterial returns 0xFFFF, not 0xFFFFFFFF.
using BackgroundBikHandle = uint16_t;
static constexpr BackgroundBikHandle kBackgroundBikInvalid = UINT16_MAX;
static constexpr int kBackgroundBikLoop = 0x1;
// VBik flags: bit 0 loops, bit 1 disables the embedded audio track.
static void* g_backgroundBik = nullptr;
static BackgroundBikHandle g_backgroundBikHandle = kBackgroundBikInvalid;
static void* g_backgroundBikMaterial = nullptr;
static unsigned int g_backgroundBikGeneration = 0;
static int g_backgroundBikTextureId = -1;
static int g_backgroundBikW = 0, g_backgroundBikH = 0;
static float g_backgroundBikU = 1.f, g_backgroundBikV = 1.f;
static float g_backgroundContentU = 1.f, g_backgroundContentV = 1.f;
static bool g_backgroundHoldBlack = false;
// HoldStock paints a full-screen black while media is not ready. Bound it so a
// slow/failed decode after disconnect→menu cannot cover the stock UI forever.
static DWORD g_backgroundHoldBlackSince = 0;
static bool g_backgroundHoldBlackExhausted = false;
static constexpr DWORD kBackgroundHoldBlackMaxMs = 750u;
bool g_backgroundUsingBik = false;
static bool g_backgroundBikLogged = false;
static unsigned int g_backgroundBikFailedGeneration = 0;
static DWORD g_backgroundBikRetryAt = 0;
// Last backend that actually replaced the stock background. Keep this across
// the intentional in-map teardown. 0=none, 1=Source Surface, 3=native BIK.
int g_backgroundLastBackend = 0;
static unsigned char* g_backgroundSurfaceRgba = nullptr;
static size_t g_backgroundSurfaceRgbaBytes = 0;

static bool BackgroundModuleSpan(HMODULE mod, uintptr_t* begin, uintptr_t* end) {
	if (!mod || !begin || !end) return false;
	auto dos = (PIMAGE_DOS_HEADER)mod;
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
	auto nt = (PIMAGE_NT_HEADERS)((uint8_t*)mod + dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE || !nt->OptionalHeader.SizeOfImage) return false;
	*begin = (uintptr_t)mod;
	*end = *begin + nt->OptionalHeader.SizeOfImage;
	return *end > *begin;
}

bool BackgroundPtrInModule(const void* p, HMODULE mod) {
	uintptr_t begin = 0, end = 0;
	return p && BackgroundModuleSpan(mod, &begin, &end)
		&& (uintptr_t)p >= begin && (uintptr_t)p < end;
}

static bool BackgroundSurfaceBindMaterial(int textureId, void* material) {
	SurfFillFlush();
	if (!g_surf || textureId < 0) return false;
	using Fn = void(__thiscall*)(void*, int, void*);
	void* raw = VGet(g_surf, kVmtSurfDrawSetTextureMaterial);
	if (!raw || !IsExec(raw)) return false;
	__try { ((Fn)raw)(g_surf, textureId, material); }
	__except (EXCEPTION_EXECUTE_HANDLER) { return false; }
	return true;
}

static void BackgroundBikRelease() {
	g_backgroundUsingBik = false;
	if (g_backgroundBikTextureId >= 0 && g_backgroundBikMaterial && g_surf && IfaceAlive(g_surf))
		BackgroundSurfaceBindMaterial(g_backgroundBikTextureId, nullptr);
	if (g_backgroundBik && g_backgroundBikHandle != kBackgroundBikInvalid
		&& IfaceAlive(g_backgroundBik)) {
		using DestroyFn = void(__thiscall*)(void*, BackgroundBikHandle);
		void* raw = VGet(g_backgroundBik, 6);
		if (raw && IsExec(raw)) {
			__try { ((DestroyFn)raw)(g_backgroundBik, g_backgroundBikHandle); }
			__except (EXCEPTION_EXECUTE_HANDLER) {}
		}
	}
	g_backgroundBikHandle = kBackgroundBikInvalid;
	g_backgroundBikMaterial = nullptr;
	g_backgroundBikGeneration = 0;
	g_backgroundBikW = g_backgroundBikH = 0;
	g_backgroundBikU = g_backgroundBikV = 1.f;
	// VBik001 is owned by valve_avi.dll; never Release or unload the interface.
	g_backgroundBik = nullptr;
}

static bool BackgroundEnsureBik(const SkeetoBackgroundNativeVideo& native) {
	if (!native.path[0]) return false;
	if (g_backgroundBikGeneration != native.generation
		|| g_backgroundBikHandle == kBackgroundBikInvalid) {
		const DWORD now = GetTickCount();
		if (g_backgroundBikFailedGeneration == native.generation
			&& (LONG)(now - g_backgroundBikRetryAt) < 0)
			return false;
		g_backgroundBikFailedGeneration = native.generation;
		g_backgroundBikRetryAt = now + 2000u;
		BackgroundBikRelease();
		if (!MenuEnsureSurf()) return false;
		g_backgroundBik = GetIface("valve_avi.dll", "VBik001");
		if (!g_backgroundBik || !IfaceAlive(g_backgroundBik)) return false;
		for (int slot = 5; slot <= 12; ++slot)
			if (!IsExec(VGet(g_backgroundBik, slot))) {
				g_backgroundBik = nullptr;
				return false;
			}
		using CreateFn = BackgroundBikHandle(__thiscall*)(void*, const char*, const char*, const char*, int);
		char materialName[64]{};
		snprintf(materialName, sizeof(materialName), "skeeto_background_%08X", native.generation);
		// This L4D2 build has the later four-argument CreateMaterial overload and
		// ReadyForSwap slot, while retaining 16-bit handles.  The flags match the
		// shipped Valve implementation verified in valve_avi.dll.
		// Preserve the BIK's embedded audio. VBik001 exposes no verified
		// per-handle volume control, so the MP4 volume slider does not apply.
		const int flags = kBackgroundBikLoop;
		BackgroundBikHandle handle = kBackgroundBikInvalid;
		__try {
			handle = ((CreateFn)VGet(g_backgroundBik, 5))(g_backgroundBik,
				materialName, native.path, nullptr, flags);
		} __except (EXCEPTION_EXECUTE_HANDLER) {
			handle = kBackgroundBikInvalid;
		}
		if (handle == kBackgroundBikInvalid) {
			Log("background: VBik001 rejected %s; stock BIK kept", native.path);
			BackgroundBikRelease();
			return false;
		}
		g_backgroundBikHandle = handle;
		g_backgroundBikGeneration = native.generation;
		using GetMaterialFn = void*(__thiscall*)(void*, BackgroundBikHandle);
		using GetTexCoordFn = void(__thiscall*)(void*, BackgroundBikHandle, float*, float*);
		using GetFrameSizeFn = void(__thiscall*)(void*, BackgroundBikHandle, int*, int*);
		__try {
			g_backgroundBikMaterial = ((GetMaterialFn)VGet(g_backgroundBik, 9))(
				g_backgroundBik, g_backgroundBikHandle);
			((GetTexCoordFn)VGet(g_backgroundBik, 10))(g_backgroundBik,
				g_backgroundBikHandle, &g_backgroundBikU, &g_backgroundBikV);
			((GetFrameSizeFn)VGet(g_backgroundBik, 11))(g_backgroundBik,
				g_backgroundBikHandle, &g_backgroundBikW, &g_backgroundBikH);
		} __except (EXCEPTION_EXECUTE_HANDLER) {
			BackgroundBikRelease();
			return false;
		}
		if (!g_backgroundBikMaterial || g_backgroundBikW <= 0 || g_backgroundBikH <= 0
			|| g_backgroundBikU <= 0.f || g_backgroundBikV <= 0.f) {
			BackgroundBikRelease();
			return false;
		}
		if (g_backgroundBikTextureId < 0) {
			using CreateIdFn = int(__thiscall*)(void*, bool);
			void* raw = VGet(g_surf, kVmtSurfCreateNewTextureID);
			if (!raw || !IsExec(raw)) { BackgroundBikRelease(); return false; }
			g_backgroundBikTextureId = ((CreateIdFn)raw)(g_surf, false);
		}
		if (g_backgroundBikTextureId < 0
			|| !BackgroundSurfaceBindMaterial(g_backgroundBikTextureId, g_backgroundBikMaterial)) {
			BackgroundBikRelease();
			return false;
		}
		Log("background: native BIK opened %dx%d texcoord=%.4f,%.4f path=%s",
			g_backgroundBikW, g_backgroundBikH, g_backgroundBikU, g_backgroundBikV, native.path);
		g_backgroundBikFailedGeneration = 0;
		g_backgroundBikRetryAt = 0;
	}
	using ReadyFn = bool(__thiscall*)(void*, BackgroundBikHandle);
	using UpdateFn = bool(__thiscall*)(void*, BackgroundBikHandle);
	bool ready = false;
	__try {
		ready = ((ReadyFn)VGet(g_backgroundBik, 8))(g_backgroundBik, g_backgroundBikHandle);
		if (ready) ((UpdateFn)VGet(g_backgroundBik, 7))(g_backgroundBik, g_backgroundBikHandle);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		BackgroundBikRelease();
		return false;
	}
	g_backgroundUsingBik = true;
	return true;
}

bool BackgroundConsoleOpen() {
	if (!g_engine || !IfaceAlive(g_engine)) return false;
	using ConVisFn = bool(__thiscall*)(void*);
	auto conVis = (ConVisFn)VGet(g_engine, 11); // IVEngineClient::Con_IsVisible
	return conVis && IsExec((void*)conVis) && conVis(g_engine);
}

static bool BackgroundInstallGameUiHook();
static int BackgroundPow2Ceil(int n) {
	if (n <= 1) return 1;
	int p = 1;
	while (p < n) {
		if (p >= 8192) return n;
		p <<= 1;
	}
	return p;
}

// VGUI procedural textures often pad to power-of-two. Sampling U/V=1 then pulls in
// empty padding and looks like a wrong aspect. GetTextureSize can also fail or
// briefly return the previous upload's size after a resize — never snap to 1,1 on
// those frames, and reject obviously stale oversized results.
static void BackgroundNoteContentUv(int frameW, int frameH) {
	if (frameW <= 0 || frameH <= 0) return;
	const int expectW = BackgroundPow2Ceil(frameW);
	const int expectH = BackgroundPow2Ceil(frameH);
	int potW = 0, potH = 0;
	const bool sized = SurfTryTextureSize(g_backgroundTextureId, &potW, &potH);
	if (!sized || potW < frameW || potH < frameH || potW > expectW || potH > expectH) {
		potW = expectW;
		potH = expectH;
	}
	g_backgroundContentU = potW > frameW ? (float)frameW / (float)potW : 1.f;
	g_backgroundContentV = potH > frameH ? (float)frameH / (float)potH : 1.f;
}

static void BackgroundClearHoldPlaceholder() {
	g_backgroundHoldBlack = false;
	g_backgroundHoldBlackSince = 0;
}

static void BackgroundResetHoldBudget() {
	BackgroundClearHoldPlaceholder();
	g_backgroundHoldBlackExhausted = false;
}

static bool BackgroundHoldStock() {
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw <= 0 || sh <= 0) return false;
	if (g_backgroundHoldBlackExhausted) return false;
	const DWORD now = GetTickCount();
	if (!g_backgroundHoldBlackSince) g_backgroundHoldBlackSince = now;
	if ((LONG)(now - g_backgroundHoldBlackSince) >= (LONG)kBackgroundHoldBlackMaxMs) {
		g_backgroundHoldBlackExhausted = true;
		BackgroundClearHoldPlaceholder();
		return false;
	}
	if (!BackgroundInstallGameUiHook()) return false;
	g_backgroundScreenX = 0;
	g_backgroundScreenY = 0;
	g_backgroundScreenW = sw;
	g_backgroundScreenH = sh;
	g_backgroundHoldBlack = true;
	g_backgroundReplaceArmed = true;
	return true;
}

static bool BackgroundDrawReplacement() {
	if (g_backgroundScreenW <= 0 || g_backgroundScreenH <= 0)
		return false;
	if (g_backgroundHoldBlack) {
		SurfColor(0, 0, 0, 255);
		SurfFill(0, 0, g_backgroundScreenW, g_backgroundScreenH);
		g_backgroundReplaceArmed = false;
		g_backgroundReplacedThisPaint = true;
		return true;
	}
	if (g_backgroundUsingBik) {
		if (g_backgroundBikTextureId < 0) return false;
		if (g_backgroundDrawBlack) {
			SurfColor(0, 0, 0, 255);
			SurfFill(g_backgroundScreenX, g_backgroundScreenY,
				g_backgroundScreenX + g_backgroundScreenW,
				g_backgroundScreenY + g_backgroundScreenH);
		}
		SurfColor(255, 255, 255, 255);
		if (!SurfDrawTexturedUv(g_backgroundDrawX0, g_backgroundDrawY0,
			g_backgroundDrawX1, g_backgroundDrawY1, g_backgroundBikTextureId,
			g_backgroundDrawU0, g_backgroundDrawV0, g_backgroundDrawU1, g_backgroundDrawV1))
			return false;
		g_backgroundReplaceArmed = false;
		g_backgroundReplacedThisPaint = true;
		g_backgroundLastBackend = 3;
		if (!g_backgroundBikLogged) {
			g_backgroundBikLogged = true;
			Log("background: replaced stock BIK via independent VBik001 material");
		}
		return true;
	}

	if (g_backgroundTextureId < 0) return false;
	if (g_backgroundDrawBlack) {
		SurfColor(0, 0, 0, 255);
		SurfFill(0, 0, g_backgroundScreenW, g_backgroundScreenH);
	}
	SurfColor(255, 255, 255, 255);
	if (!SurfDrawTexturedUv(g_backgroundDrawX0, g_backgroundDrawY0,
		g_backgroundDrawX1, g_backgroundDrawY1, g_backgroundTextureId,
		g_backgroundDrawU0, g_backgroundDrawV0, g_backgroundDrawU1, g_backgroundDrawV1))
		return false;
	g_backgroundReplaceArmed = false;
	g_backgroundReplacedThisPaint = true;
	g_backgroundLastBackend = 1;
	if (!g_backgroundReplaceLogged) {
		g_backgroundReplaceLogged = true;
		Log("background: replaced stock BIK in CL4DBasePanel::PaintBackground custom=%d",
			g_backgroundTextureId);
	}
	return true;
}

static void __fastcall Hooked_BackgroundGameUiPaint(void* ecx, void*);

bool BackgroundIsGameUiPaintHook(const void* address) {
    return address == (void*)&Hooked_BackgroundGameUiPaint;
}

static void __fastcall Hooked_BackgroundGameUiPaint(void* ecx, void*) {
	// This is CL4DBasePanel::PaintBackground itself.  Drawing here keeps the
	// custom frame below all original menu children and avoids a global D3D hook.
	const bool replaced = g_backgroundReplaceArmed && BackgroundDrawReplacement();
	if (!replaced && g_backgroundOrigGameUiPaint)
		g_backgroundOrigGameUiPaint(ecx);
	MainUiPaintUnderlay(); // Still below native children/popups; never poll homepage input here.
}

bool BackgroundLocateGameUiPaint(HMODULE mod,void*** outSlot,uintptr_t* outPaint) {
    static HMODULE cachedModule=nullptr;static DWORD cachedStamp=0,cachedSize=0;
    static void** cachedSlot=nullptr;static uintptr_t cachedPaint=0;
    if(!mod||!outSlot||!outPaint)return false;
    const auto imageDos=(PIMAGE_DOS_HEADER)mod;
    const auto imageNt=(PIMAGE_NT_HEADERS)((uint8_t*)mod+imageDos->e_lfanew);
    if(cachedModule==mod&&cachedStamp==imageNt->FileHeader.TimeDateStamp&&cachedSize==imageNt->OptionalHeader.SizeOfImage&&cachedSlot) {
        // Fast reacquisition after our own removal; preserve another owner's slot.
        if(!PtrCommitted(cachedSlot)||*cachedSlot!=(void*)cachedPaint||!IsExec((void*)cachedPaint))return false;
        *outSlot=cachedSlot;*outPaint=cachedPaint;return true;
    }
	// L4D2 CL4DBasePanel::PaintBackground.  Resolve by code shape, then locate
	// its unique vtable entry; a game update that changes either simply disables
	// replacement and leaves the stock BIK untouched.
	const uintptr_t paint = FindPat("gameui.dll",
		"55 8B EC 83 EC 14 56 8B F1 80 BE 78 02 00 00 00 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B C8");
	if (!paint) {
		Log("background: CL4DBasePanel::PaintBackground pattern missing; stock BIK kept");
		return false;
	}
	auto dos = (PIMAGE_DOS_HEADER)mod;
	auto nt = (PIMAGE_NT_HEADERS)((uint8_t*)mod + dos->e_lfanew);
	const uintptr_t base = (uintptr_t)mod;
	void** found = nullptr;
	int hits = 0;
	auto sec = IMAGE_FIRST_SECTION(nt);
	for (WORD si = 0; si < nt->FileHeader.NumberOfSections; ++si) {
		if (!(sec[si].Characteristics & IMAGE_SCN_MEM_READ)
			|| (sec[si].Characteristics & IMAGE_SCN_MEM_EXECUTE))
			continue;
		DWORD span = sec[si].Misc.VirtualSize;
		if (sec[si].SizeOfRawData > span) span = sec[si].SizeOfRawData;
		const uintptr_t begin = base + sec[si].VirtualAddress;
		const uintptr_t end = begin + span;
		for (uintptr_t p = begin + 128 * sizeof(void*); p + sizeof(void*) <= end; p += sizeof(void*)) {
			void** slot = (void**)p;
			if ((uintptr_t)*slot != paint) continue;
			// PaintBackground is vtable slot 127 in this branch.  Validate the vtable
			// boundary and neighbours before touching read-only gameui memory.
			if (!IsExec(slot[-127]) || IsExec(slot[-128]) || !IsExec(slot[-1]) || !IsExec(slot[1]))
				continue;
			found = slot;
			++hits;
		}
	}
	if (hits != 1 || !found) {
		Log("background: CL4DBasePanel paint vtable candidates=%d; stock BIK kept", hits);
		return false;
	}
    cachedModule=mod;cachedStamp=imageNt->FileHeader.TimeDateStamp;cachedSize=imageNt->OptionalHeader.SizeOfImage;
    cachedSlot=found;cachedPaint=paint;*outSlot=found;*outPaint=paint;return true;
}

static bool BackgroundInstallGameUiHook() {
	if (g_backgroundGameUiHooked) return true;
	const DWORD now = GetTickCount();
	if (g_backgroundGameUiRetryAt && (LONG)(now - g_backgroundGameUiRetryAt) < 0)
		return false;
	g_backgroundGameUiRetryAt = now + 2000u;
	HMODULE mod = GetModuleHandleA("gameui.dll");
	if (!mod) return false;
	uintptr_t paint=0;void** found=nullptr;
	if(!BackgroundLocateGameUiPaint(mod,&found,&paint))return false;
	void* prev = nullptr;
	if (!VtProtectWrite(found, (void*)&Hooked_BackgroundGameUiPaint, &prev)
		|| prev != (void*)paint) {
		if (prev && *found == (void*)&Hooked_BackgroundGameUiPaint)
			VtProtectWrite(found, prev, nullptr);
		Log("background: CL4DBasePanel paint hook install failed; stock BIK kept");
		return false;
	}
	g_backgroundOrigGameUiPaint = (BackgroundGameUiPaintFn)prev;
	g_backgroundGameUiPaintSlot = found;
	g_backgroundGameUiModule = mod;
	g_backgroundGameUiHooked = true;
	g_backgroundGameUiRetryAt = 0;
	Log("background: CL4DBasePanel paint hook installed slot=%p orig=%p", found, prev);
	return true;
}

static void BackgroundRemoveGameUiHook() {
	g_backgroundReplaceArmed = false;
	if (!g_backgroundGameUiHooked) return;
	if (g_backgroundGameUiModule && GetModuleHandleA("gameui.dll") == g_backgroundGameUiModule
		&& g_backgroundGameUiPaintSlot && PtrCommitted(g_backgroundGameUiPaintSlot)
		&& *g_backgroundGameUiPaintSlot == (void*)&Hooked_BackgroundGameUiPaint) {
		VtProtectWrite(g_backgroundGameUiPaintSlot, (void*)g_backgroundOrigGameUiPaint, nullptr);
	}
	g_backgroundGameUiHooked = false;
	g_backgroundGameUiPaintSlot = nullptr;
	g_backgroundGameUiModule = nullptr;
	Log("background: CL4DBasePanel paint hook removed");
}

static void BackgroundRestoreOriginal() {
	BackgroundResetHoldBudget();
	g_backgroundReplaceArmed = false;
	if (!g_mainUiUnderlay.load(std::memory_order_acquire)) BackgroundRemoveGameUiHook();
	BackgroundBikRelease();
	g_backgroundTextureSerial = 0;
	if (g_backgroundSurfaceRgba) {
		free(g_backgroundSurfaceRgba);
		g_backgroundSurfaceRgba = nullptr;
		g_backgroundSurfaceRgbaBytes = 0;
	}
}

using BackgroundSurfaceDelete = bool(__thiscall*)(void*, int);

static BackgroundSurfaceDelete BackgroundFindTextureDelete() {
	// Retail Surface031 slot 33 forwards the ID to TextureDictionary::DestroyTexture.
	// Its return byte is always zero; it is not a success flag.
	const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"vguimatsurface.dll"));
	void* fn = VGet(g_surf, 33);
	if (!base || reinterpret_cast<uintptr_t>(fn) != base + 0x8490) return nullptr;
	static constexpr unsigned char expected[] = {
		0x55,0x8b,0xec,0xe8,0x28,0xec,0x00,0x00,0x8b,0x4d,0x08,0x8b,0x10,0x8b,
		0x52,0x04,0x51,0x8b,0xc8,0xff,0xd2,0x32,0xc0,0x5d,0xc2,0x04,0x00
	};
	unsigned char code[sizeof(expected)]{};
	return skmem::Copy(code, fn, sizeof(code)) && !memcmp(code, expected, sizeof(code))
		? reinterpret_cast<BackgroundSurfaceDelete>(fn) : nullptr;
}

static bool BackgroundUploadFrame(int id, const SkeetoBackgroundFrame& frame) {
	if (SurfSetTextureBGRX(id, frame.bgra, frame.width, frame.height)) return true;
	const size_t need = (size_t)frame.width * frame.height * 4u;
	if (need > g_backgroundSurfaceRgbaBytes) {
		void* next = realloc(g_backgroundSurfaceRgba, need);
		if (!next) return false;
		g_backgroundSurfaceRgba = (unsigned char*)next;
		g_backgroundSurfaceRgbaBytes = need;
	}
	for (size_t i = 0; i < need; i += 4) {
		g_backgroundSurfaceRgba[i + 0] = frame.bgra[i + 2];
		g_backgroundSurfaceRgba[i + 1] = frame.bgra[i + 1];
		g_backgroundSurfaceRgba[i + 2] = frame.bgra[i + 0];
		g_backgroundSurfaceRgba[i + 3] = 255;
	}
	SurfSetTextureRGBA(id, g_backgroundSurfaceRgba, frame.width, frame.height, 1);
	return true;
}

static bool BackgroundEnsureTexture(const SkeetoBackgroundFrame& frame) {
	if (!MenuEnsureSurf() || !frame.bgra || frame.width <= 0 || frame.height <= 0) return false;
	const int previousId = g_backgroundTextureId;
	const bool needsNewTexture = previousId < 0
		|| g_backgroundTextureW != frame.width || g_backgroundTextureH != frame.height;
	if (!needsNewTexture && g_backgroundTextureSerial == frame.serial) return true;

	int id = previousId;
	BackgroundSurfaceDelete release = nullptr;
	if (needsNewTexture) {
		// Surface binds procedural dimensions when the ID is first uploaded.
		// A later upload to the same ID replaces backing pixels, not the allocation.
		// Never send a different rectangle to that ID.
		release = BackgroundFindTextureDelete();
		if (!release) return false;
		using CreateIdFn = int(__thiscall*)(void*, bool);
		auto create = (CreateIdFn)VGet(g_surf, kVmtSurfCreateNewTextureID);
		if (!create || !IsExec((void*)create)) return false;
		id = create(g_surf, true);
		if (id < 0 || id == previousId) return false;
	}
	if (!BackgroundUploadFrame(id, frame)) {
		if (needsNewTexture) release(g_surf, id);
		return false;
	}
	if (needsNewTexture) {
		int width = 0, height = 0;
		if (!SurfTryTextureSize(id, &width, &height)
			|| width < frame.width || height < frame.height) {
			release(g_surf, id);
			return false;
		}
		if (previousId >= 0) {
			release(g_surf, previousId);
			Log("background: resized video texture %dx%d -> %dx%d",
				g_backgroundTextureW, g_backgroundTextureH, frame.width, frame.height);
		}
		g_backgroundTextureId = id;
		g_backgroundTextureW = frame.width;
		g_backgroundTextureH = frame.height;
	}
	g_backgroundTextureSerial = frame.serial;
	BackgroundNoteContentUv(frame.width, frame.height);
	return true;
}

static bool BackgroundPrepareDrawDimensions(int width, int height, int fit,
	float texU, float texV) {
	if (width <= 0 || height <= 0 || texU <= 0.f || texV <= 0.f) return false;
	int sx = 0, sy = 0, sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh))
		return false;
	if (sw <= 0 || sh <= 0) return false;
	int x0 = sx, y0 = sy, x1 = sx + sw, y1 = sy + sh;
	float u0 = 0.f, v0 = 0.f, u1 = 1.f, v1 = 1.f;
	bool black = false;
	if (fit == SKEETO_BG_CONTAIN) {
		const double src = (double)width / (double)height;
		const double dst = (double)sw / (double)sh;
		if (src > dst) {
			const int h = (int)(sw / src + 0.5);
			y0 = sy + (sh - h) / 2; y1 = y0 + h;
		} else {
			const int w = (int)(sh * src + 0.5);
			x0 = sx + (sw - w) / 2; x1 = x0 + w;
		}
		black = true;
	} else if (fit == SKEETO_BG_COVER) {
		const double src = (double)width / (double)height;
		const double dst = (double)sw / (double)sh;
		if (src > dst) {
			const float visible = (float)(dst / src);
			u0 = (1.f - visible) * 0.5f * texU;
			u1 = texU - u0;
		} else if (src < dst) {
			const float visible = (float)(src / dst);
			v0 = (1.f - visible) * 0.5f * texV;
			v1 = texV - v0;
		}
	}
	if (fit != SKEETO_BG_COVER || (u0 == 0.f && u1 == 1.f)) u1 = texU;
	if (fit != SKEETO_BG_COVER || (v0 == 0.f && v1 == 1.f)) v1 = texV;
	g_backgroundScreenX = sx;
	g_backgroundScreenY = sy;
	g_backgroundScreenW = sw;
	g_backgroundScreenH = sh;
	g_backgroundDrawX0 = x0;
	g_backgroundDrawY0 = y0;
	g_backgroundDrawX1 = x1;
	g_backgroundDrawY1 = y1;
	g_backgroundDrawU0 = u0;
	g_backgroundDrawV0 = v0;
	g_backgroundDrawU1 = u1;
	g_backgroundDrawV1 = v1;
	g_backgroundDrawBlack = black;
	return true;
}

static bool BackgroundPrepareDraw(const SkeetoBackgroundFrame& frame) {
	if (g_backgroundTextureId >= 0)
		BackgroundNoteContentUv(frame.width, frame.height);
	return BackgroundPrepareDrawDimensions(frame.width, frame.height, frame.fit,
		g_backgroundContentU, g_backgroundContentV);
}

static void BackgroundPaintBeforeOriginal(int mode) {
	const int pauseRequest=g_backgroundPauseRequest.exchange(-1,std::memory_order_acq_rel);
	BackgroundSyncVolumeFromConVar();
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn() || !g_optBackgroundEngine
		|| !g_backgroundCoreInitialized.load(std::memory_order_acquire)
		|| g_backgroundShutdownPending.load(std::memory_order_acquire)) {
		if (g_backgroundWasMenuActive) {
			SkeetoBackgroundSetMenuActive(false);
			BackgroundRestoreOriginal();
			g_backgroundWasMenuActive = false;
		}
		return;
	}
	const bool mainMenu = g_engine && !EngConnected() && !EngInGame() && !EngDrawingLoading()
		&& (mode & kPaintUiPanels) != 0;
	SkeetoBackgroundSetMenuActive(mainMenu);
	if(pauseRequest>=0&&mainMenu){const auto state=SkeetoBackgroundGetPlayback();SkeetoBackgroundSetPaused(pauseRequest==2?!state.paused:pauseRequest==1);}
	if (!mainMenu) {
		if (g_backgroundWasMenuActive) BackgroundRestoreOriginal();
		else BackgroundResetHoldBudget();
		g_backgroundWasMenuActive = false;
		return;
	}
	g_backgroundWasMenuActive = true;
	if (SkeetoBackgroundPumpMp4Advance()) {
		const char* id = SkeetoBackgroundCurrentId();
		if (id && id[0]) {
			strncpy(g_backgroundId, id, sizeof(g_backgroundId) - 1);
			g_backgroundId[sizeof(g_backgroundId) - 1] = 0;
			RequestDeferredSettingsSave(GetTickCount() + 800);
		}
	}
	if (!g_backgroundScanAttempted) {
		g_backgroundScanAttempted = true;
		SkeetoBackgroundScan();
		const char* id = SkeetoBackgroundCurrentId();
		if (id && id[0]) {
			strncpy(g_backgroundId, id, sizeof(g_backgroundId) - 1);
			g_backgroundId[sizeof(g_backgroundId) - 1] = 0;
		}
	}
	if (SkeetoBackgroundCurrentType() == SKEETO_BG_VIDEO_BIK) {
		SkeetoBackgroundNativeVideo native{};
		if (!SkeetoBackgroundAcquireNativeVideo(&native)) {
			if (SkeetoBackgroundLoadFailed()) {
				BackgroundRestoreOriginal();
				return;
			}
			if (g_backgroundUsingBik && g_backgroundBikTextureId >= 0) {
				BackgroundResetHoldBudget();
				if (BackgroundInstallGameUiHook()) g_backgroundReplaceArmed = true;
				return;
			}
			// Budget exhausted → leave stock PaintBackground visible (no black cover).
			if (!BackgroundHoldStock()) g_backgroundReplaceArmed = false;
			return;
		}
		if (!g_backgroundUsingBik) {
			if (g_backgroundSurfaceRgba) {
				free(g_backgroundSurfaceRgba);
				g_backgroundSurfaceRgba = nullptr;
				g_backgroundSurfaceRgbaBytes = 0;
			}
		}
		if (!BackgroundEnsureBik(native)
			|| !BackgroundPrepareDrawDimensions(g_backgroundBikW, g_backgroundBikH,
				native.fit, g_backgroundBikU, g_backgroundBikV)) {
			if (SkeetoBackgroundLoadFailed() || !BackgroundHoldStock())
				BackgroundRestoreOriginal();
			return;
		}
		// Hook discovery may be temporarily unavailable while gameui is still
		// settling. Keep the valid native material alive and let the stock panel
		// draw this Paint instead of recreating the BIK decoder every frame.
		if (!BackgroundInstallGameUiHook()) return;
		BackgroundResetHoldBudget();
		g_backgroundReplacedThisPaint = false;
		g_backgroundReplaceArmed = true;
		return;
	}
	if (g_backgroundUsingBik || g_backgroundBikHandle != kBackgroundBikInvalid)
		BackgroundBikRelease();
	SkeetoBackgroundFrame frame{};
	if (!SkeetoBackgroundAcquireFrame(&frame) || !BackgroundEnsureTexture(frame)) {
		if (SkeetoBackgroundLoadFailed()) {
			BackgroundRestoreOriginal();
			return;
		}
		if (g_backgroundTextureId >= 0 && g_backgroundTextureW > 0 && g_backgroundTextureH > 0
			&& BackgroundPrepareDrawDimensions(g_backgroundTextureW, g_backgroundTextureH,
				SkeetoBackgroundFitMode(), g_backgroundContentU, g_backgroundContentV)
			&& BackgroundInstallGameUiHook()) {
			BackgroundResetHoldBudget();
			g_backgroundReplaceArmed = true;
			return;
		}
		if (!BackgroundHoldStock()) g_backgroundReplaceArmed = false;
		return;
	}
	BackgroundResetHoldBudget();
	// Arm only after a valid custom frame and texture exist.  The gameui hook
	// replaces CL4DBasePanel's stock BIK at its exact background layer.
	if (!BackgroundPrepareDraw(frame) || !BackgroundInstallGameUiHook()) return;
	g_backgroundReplacedThisPaint = false;
	g_backgroundReplaceArmed = true;
}

static void BackgroundPaintAfterOriginal() {
	if (!g_backgroundReplaceArmed) return;
	g_backgroundReplaceArmed = false;
	if (!g_backgroundReplacedThisPaint && !g_backgroundMissLogged) {
		g_backgroundMissLogged = true;
		Log("background: CL4DBasePanel background draw not observed in EngineVGui::Paint");
	}
}





// Resolution-aware menu scale. 100% means the established 1080p size; higher
// resolutions grow proportionally, while the design fit remains a hard cap for
// small/windowed clients.
void MenuUpdateScale() {
	int cw = 0, ch = 0;
	g_gameHwnd = FindGameWindow();
	RECT crc{};
	if (g_gameHwnd && GetClientRect(g_gameHwnd, &crc)) {
		cw = crc.right - crc.left;
		ch = crc.bottom - crc.top;
	}
	if (cw < 80 || ch < 80) {
		if (MenuEnsureSurf())
			SurfGetScreenSize(&cw, &ch);
	}
	g_menuClientCw = cw;
	g_menuClientCh = ch;
	if (cw < 80 || ch < 80) {
		g_menuScale = 1.f;
		g_menuW = MenuFrameDesignW();
		g_menuH = (int)(g_menuFrameDesignH * g_menuScale + 0.5f);
		if (g_menuH < 160) g_menuH = 160;
		g_menuOx = 10;
		g_menuOy = 10;
		return;
	}
	const float sx = (float)(cw - 2 * kMenuMargin) / (float)kMenuDesignW;
	const float sy = (float)(ch - 2 * kMenuMargin) / (float)kMenuDesignH;
	const float fit = (sx < sy) ? sx : sy;
	float s = (float)ch / 1080.f;
	if (s > fit) s = fit;
	if (s > 2.f) s = 2.f;
	if (s < 0.50f) s = 0.50f;
	s *= (float)g_uiSizePct / 100.f;
	if (s < 0.40f) s = 0.40f;
	g_menuScale = s;
	g_menuW = (int)(MenuFrameDesignW() * s + 0.5f);
	if (g_menuW > cw - 2 * kMenuMargin) g_menuW = cw - 2 * kMenuMargin;
	if (g_menuW < 200) g_menuW = 200;
	g_menuH = (int)(g_menuFrameDesignH * s + 0.5f);
	if (g_menuH > ch - 2 * kMenuMargin) g_menuH = ch - 2 * kMenuMargin;
	if (g_menuH < 160) g_menuH = 160;
	MenuPlacePanelXY();
}


// SurfEnsureSpeedTimerFonts → skeeto_elim_hud.cpp
// SurfEnsureDmg* → skeeto_client_dmg_num.cpp

void HudPanelShadow(int x, int y, int w, int h) {
	SurfColor(0, 0, 0, 52);
	SurfFill(x + 3, y + 3, x + w + 3, y + h + 3);
}

void HudGlassBody(int x, int y, int w, int h) {
	SurfColor(8, 10, 16, 96);
	SurfFill(x, y, x + w, y + h);
	SurfColor(255, 255, 255, 18);
	SurfFill(x + 1, y + 1, x + w - 1, y + 2);
}

void HudCornerBrackets(int x, int y, int w, int h, int len, COLORREF c, int alpha) {
	const int ar = GetRValue(c), ag = GetGValue(c), ab = GetBValue(c);
	SurfColor(ar, ag, ab, alpha);
	SurfFill(x, y, x + len, y + 1);
	SurfFill(x, y, x + 1, y + len);
	SurfFill(x + w - len, y, x + w, y + 1);
	SurfFill(x + w - 1, y, x + w, y + len);
	SurfFill(x, y + h - 1, x + len, y + h);
	SurfFill(x, y + h - len, x + 1, y + h);
	SurfFill(x + w - len, y + h - 1, x + w, y + h);
	SurfFill(x + w - 1, y + h - len, x + w, y + h);
}

void HudTopAccent(int x, int y, int w, COLORREF c, int h) {
	SurfColor(GetRValue(c), GetGValue(c), GetBValue(c), 230);
	SurfFill(x, y, x + w, y + h);
	SurfColor(255, 255, 255, 50);
	SurfFill(x, y + h, x + w, y + h + 1);
}

void HudSideAccent(int x, int y, int h, COLORREF c, int w) {
	SurfColor(GetRValue(c), GetGValue(c), GetBValue(c), 230);
	SurfFill(x, y, x + w, y + h);
	SurfColor(255, 255, 255, 60);
	SurfFill(x + w, y, x + w + 1, y + h);
}

void HudTagPill(int x, int y, unsigned long font, const wchar_t* text, COLORREF fg, COLORREF bg) {
	if (!font || !text || !text[0]) return;
	const int tw = SurfTextWFont(font, text);
	const int pad = 4;
	SurfColor(GetRValue(bg), GetGValue(bg), GetBValue(bg), 180);
	SurfFill(x, y, x + tw + pad * 2, y + 14);
	SurfTextAt(font, x + pad, y, fg, text);
}

void HudSegGauge(int x, int y, int w, int h, int pct, COLORREF fg, int segs) {
	if (segs < 2) segs = 2;
	if (pct < 0) pct = 0;
	if (pct > 100) pct = 100;
	const int gap = 2;
	const int segW = (w - gap * (segs - 1)) / segs;
	for (int i = 0; i < segs; ++i) {
		const int sx = x + i * (segW + gap);
		SurfColor(255, 255, 255, 22);
		SurfFill(sx, y, sx + segW, y + h);
		const int thresh = (i + 1) * 100 / segs;
		if (pct >= thresh) {
			SurfColor(GetRValue(fg), GetGValue(fg), GetBValue(fg), 220);
			SurfFill(sx, y, sx + segW, y + h);
		}
	}
}

void HudIntensityColor(int iv, int* r, int* g, int* b) {
	if (!r || !g || !b) return;
	*r = 80; *g = 220; *b = 120;
	if (iv >= 85) { *r = 255; *g = 72; *b = 72; }
	else if (iv >= 50) { *r = 255; *g = 186; *b = 64; }
}

static void HudGlassPanel(int x, int y, int w, int h, int stripe, COLORREF accent, bool preview, int headerH = 22) {
	if (headerH < 18) headerH = 18;
	if (headerH > h - 4) headerH = h - 4;
	HudPanelShadow(x, y, w, h);
	HudGlassBody(x, y, w, h);
	HudSideAccent(x, y, h, accent, stripe > 0 ? stripe : 3);
	SurfColor(255, 255, 255, 40);
	SurfFill(x + stripe, y, x + w, y + 1);
	SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), 36);
	SurfFill(x + stripe, y + 1, x + w - 1, y + headerH);
	if (preview) {
		SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), 180);
		SurfOutline(x, y, x + w, y + h);
	}
}

// ElimPaintHud / SpeedPaintHud / TimerPaintHud / RoundElapsedMs → skeeto_elim_hud.cpp

// void ClockPaintHud → skeeto_clock_hud.cpp


// INetChannelInfo::GetRemoteFramerate after GetTotalPackets in L4D2 HL2SDK layout.
// Stock L4D2 net_graph prints sv as 1/frameTime (Hz), Var as stdev*1000 (msec).
// NetGraphHudRemoteFramerate → skeeto_netgraph_hud.cpp

// Engine lerp: max(cl_interp, cl_interp_ratio / cl_updaterate) when ratio > 0.
// Takes ConVar pointers so callers that sample repeatedly can cache the lookups.
// NetGraphHudLerpMsFrom → skeeto_netgraph_hud.cpp

// NetGraphHudClientLerpMs → skeeto_netgraph_hud.cpp

// NetGraphHudSample → skeeto_netgraph_hud.cpp




// Official chapter counts (c1..c14). Dark Carnival=5, Cold Stream=4, etc.


// Custom map prefix before "_mN" (e.g. uf_m2_xxx -> "uf"). Empty if none.



// Bound scan of loose maps/*.bsp once per stem; also track session max for VPK-only packs.



unsigned long g_teamFont = 0;
int g_teamFontPx = 0;
unsigned long g_teamFontSm = 0;
int g_teamFontSmPx = 0;
unsigned long g_teamFontLg = 0;
int g_teamFontLgPx = 0;
unsigned long g_dirFont = 0;
int g_dirFontPx = 0;
static constexpr int kDirHudFontPx = 24;
unsigned long g_teamWorldFont = 0;

// =============================================================================



// Layout/text and AV are sampled only while this HUD is visible, at most 1 Hz.
// Paint uses cached extents; no VA-region scan, engine cache enumeration or I/O.


// Mod VTFs often pack "big icon + small icon" side-by-side. Drawing UV 0–1 = ghost duplicate.
// Return UV width (s1) to use from the left; 1.f = full texture.


// Vanilla HUD weapon panel uses vgui/hud/icon_* (weapon TextureData), not iconsheet equip tiles.
// L4D1 sheet names are traps: equip_rifle = hunting rifle, equip_machinegun = M16.
// Prefer icon_* FIRST so weapon/HUD mods that replace those materials show correctly;
// fall back to iconsheet UV, then text. Do not sheet-first (breaks mod icons).

// vanillaOnly unused for primary (see TeamHudDrawPrimaryIcon). Kept for secondary/items.


// Character HUD slots: 0 Nick / 1 Rochelle / 2 Coach / 3 Ellis / 4 Bill / 5 Zoey / 6 Francis / 7 Louis.
// Layout positions use player order (ent index), not character — faces still use m_survivorCharacter.





















// Cheap local-only control edge tracker. Five handle reads at most every 50 ms,
// only while the rescue notice option is enabled; no player/entity scan.














// Close-range kill emblems need to read clearly even at 1080p. The optional
// global resolution scale still applies on top for 1440p/4K users.




















void StatusHudNameId(wchar_t* out, int outN, const wchar_t* name, int uid, bool showUid) {
	if (!out || outN <= 0) return;
	const wchar_t* n = (name && name[0]) ? name : L"?";
	if (showUid && uid > 0) swprintf_s(out, outN, L"%s（%d）", n, uid);
	else swprintf_s(out, outN, L"%s", n);
}









// Hazard tags HUD — ground molotov / bile jar (throw-timed).
// Throw path hooks ClientUx only when ground timers enabled.
// =============================================================================
// Menu layout contract (also docs/agent-guides/menu-and-settings.md):
// - Max 9 numbered options per subpage, starting at [1].
// - Paginate only when total > 9. Earlier subpages MUST be full (9) before a
//   later subpage exists — e.g. 14 items => 9+5, never 8+6. After deletes,
//   backfill from later pages into earlier empty slots.
// - Toggle rows: col() green/red. Enter-settings / multi-choice / one-shot /
//   inert rows: white cText (cMuted when locked). Never leave enter-settings green.
// - A value adjusted with -/+ must show "- / + 调节" beside that value, in
//   cAdjust yellow/orange; a footer-only hint is too easy to miss.
// - Main-menu root options stay concise and do not carry an entry suffix in either
//   language; their page position already signals navigation. Inside feature pages,
//   clickable setup pages say "【进入设置】" and read-only pages say "【进入说明】"
//   on the entry row (localized equivalents in English).
// - Multi-page row order and page count should come from the same descriptor or setting range.
// - UI strings: skeeto_ui_text.h / skeeto_ui_en.inc (CN default + EN fallback).
#include "nativeui/skeeto_nativeui_menu.h"

const wchar_t* ThrowLandStyleName() {
	switch (g_throwLandStyle) {
	case kThrowStyleBeam: return UiText(UiId::ThrowLandStyleBeam, L"光束");
	case kThrowStyleHelix: return UiText(UiId::ThrowLandStyleHelix, L"螺旋轨道");
	case kThrowStyleTunnel: return UiText(UiId::ThrowLandStyleTunnel, L"全息通道");
	default: return UiText(UiId::ThrowLandStyleClassic, L"原版线条");
	}
}
const wchar_t* ThrowLandStyleHint() {
	switch (g_throwLandStyle) {
	case kThrowStyleBeam: return UiText(UiId::ThrowLandBeamHint, L"    冰蓝软边包住白色亮芯，形成连续光束。");
	case kThrowStyleHelix: return UiText(UiId::ThrowLandHelixHint, L"    青紫双色绕预测中心线盘旋，形成动态螺旋轨道。");
	case kThrowStyleTunnel: return UiText(UiId::ThrowLandTunnelHint, L"    绿色截面环与边轨组成全息通道，中心线指示实际弹道。");
	default: return UiText(UiId::ThrowLandClassicHint, L"    保留原来的细线与落点标记，画面最简洁。");
	}
}

#include "clientux/scan/skeeto_clientux_scan_kinds.h"
int ElimHudMenuPageCount();
int HitFeedbackMenuPageCount();
int HitFeedbackMenuPageCount();
int KillFeedMenuPageCount();
int UpgradeAmmoHudMenuPageCount();
int MateAlertMenuPageCount();
int InteractHudMenuPageCount();
int TeamHealthMenuPageCount();
int ExtraAmmoHudMenuPageCount();
int AdrenalineHudMenuPageCount();
int ShoveHudMenuPageCount();
int HazardHudMenuPageCount();
int DirectorHudMenuPageCount();
int DirectorPhaseHudMenuPageCount();
int VoiceHudMenuPageCount();
int BwSelfHudMenuPageCount();
int WitchStartleHudMenuPageCount();
int TankSpawnNoticeMenuPageCount();
int TankRockNoticeMenuPageCount();
int SiPresenceHudMenuPageCount();
int TankTargetHudMenuPageCount();
int DamageSourceHudMenuPageCount();
int FriendlyFireHudMenuPageCount();
int SiAggroHudMenuPageCount();
int WitchRageHudMenuPageCount();
int BossDmgBoardHudMenuPageCount();
int IgniteHudMenuPageCount();
int WitchHpHudMenuPageCount();
int TongueCutHudMenuPageCount();
int LaserRoundNoticeMenuPageCount();
int ClientDmgNumMenuPageCount();
int ThrowNoticeHudMenuPageCount();
int FireGateHudMenuPageCount();
void ClampUpgradeAmmoHud();

#define SKEETO_CLIENT_RUNTIME_MENU_IDS 1
#include "menu/pages/skeeto_combat_visual_menu.h"
#include "menu/shell/skeeto_menu_shell_pages.h"
#include "menu/pages/skeeto_xhair_menu.h"
#include "menu/pages/skeeto_cf_xhair_menu.h"
#undef SKEETO_CLIENT_RUNTIME_MENU_IDS

#define SKEETO_CLIENT_RUNTIME_MENU_IDS 1
#include "menu/pages/skeeto_custom_hud_hub_menu.h"
#include "menu/pages/skeeto_fastload_menu.h"
#include "menu/pages/skeeto_navigation_menu.h"
#include "nativeui/skeeto_nativeui_game_menu.h"
#include "ui_main/skeeto_ui_main_menu.h"
#include "ui_esc/skeeto_ui_esc_menu.h"
#include "menu/pages/skeeto_supply_radar_menu.h"
#include "menu/pages/skeeto_background_menu.h"
#include "menu/pages/skeeto_help_debug_menu.h"
#include "menu/pages/skeeto_skeeto_script_menu.h"
#include "menu/pages/skeeto_sound_volume_menu.h"
#include "menu/pages/skeeto_career_archive_menu.h"
#include "menu/pages/skeeto_cfg_override_menu.h"
#include "menu/pages/skeeto_last_music_menu.h"
#include "menu/pages/skeeto_safe_music_menu.h"
#include "menu/pages/skeeto_client_convenience_menu.h"
#include "menu/pages/skeeto_local_listen_menu.h"
#include "menu/pages/skeeto_crash_guard_menu.h"
#include "menu/pages/skeeto_interact_scan_menu.h"
#include "menu/pages/skeeto_supply_scan_menu.h"
#include "menu/pages/skeeto_audio_client_menu.h"
#include "menu/pages/skeeto_visual_client_menu.h"
#include "menu/pages/skeeto_stock_hud_menu.h"
#include "menu/pages/skeeto_platform_menu.h"
#include "menu/pages/skeeto_client_feature_menu.h"
#include "menu/pages/skeeto_si_warning_hud_menu.h"
#include "menu/pages/skeeto_world_names_menu.h"
#include "menu/pages/skeeto_survivor_glow_menu.h"
#include "shared/skeeto_survivor_glow_palette.h"
#include "menu/pages/skeeto_tab_board_menu.h"
#include "menu/pages/skeeto_overlay_hud_menu.h"
#include "menu/pages/skeeto_plugins_menu.h"
#include "menu/pages/skeeto_cf_feedback_menu.h"
#undef SKEETO_CLIENT_RUNTIME_MENU_IDS

int MenuPageSubCount(int page) {
	switch (page) {
	case kMenuPageSearch: return MenuDiscoveryPageCount(page);
	case kMenuPagePluginPlatform: case kMenuPagePluginPage:return PluginMenuPageCount(page);
	case kMenuPageChatUi: case kMenuPageConsoleUi: return MenuPageCountForItems(NativeUiMenuCount(NativeUiMenuTarget(page)));
	case kMenuPageViewModel: return ViewModelMenuPageCount();
	case kMenuPageFastLoad: case kMenuPageFastLoadExperiments: return FastLoadMenuPageCount(page);
	case kMenuPageRoot: return MenuShellRootPageCount();
	case kMenuPageNavigation: return MenuPageCountForItems(NavCategoryItemCount());
	case kMenuPageNavDisplay: return NavMenuPageCount(page);
	case kMenuPageNavRoute: return MenuPageCountForItems(NavMenuPageRows(page, 0));
	case kMenuPageCombatVisual: return CombatVisualMenuPageCount();
	case kMenuPageSupplyRadar: return RadarMainMenuPageCount();
	case kMenuPageSupplyRadarItems: return MenuPageCountForItems(RadarMenuItemCount(false));
	case kMenuPageSupplyRadarLayout: return MenuPageCountForItems(RadarMenuItemCount(true));
	case kMenuPageOverlayHud: return MenuPageCountForItems(OverlayHudRootMenuItemCount());
	case kMenuPageOverlayAmmo: case kMenuPageOverlayReload: case kMenuPageOverlayFireGate:
		return MenuPageCountForItems(OverlayHudEditMenuItemCountForPage(page));

	case kMenuPageHitFeedback: return HitFeedbackMenuPageCount();
	case kMenuPageCfCrosshair: return MenuPageCountForItems((int)_countof(kCfXhairMenuItems)); // 9+2
	case kMenuPageFeedbackPicker: return FeedbackPickerPageCount(); // 动态列表页数
	case kMenuPageCfFeedback: return MenuPageCountForItems((int)_countof(kCfFeedbackMenuItems)); // 18 项 2 页
	case kMenuPageMenuStyle: return MenuShellStylePageCount();
	case kMenuPageSafeMusicList: return MenuPageCountForItems(SafeMusicCatalog().count);
	case kMenuPageLastMusic: return MenuPageCountForItems(SinglePageMenuItemCount(kLastMusicMenuItems));
	case kMenuPageSafeMusic: return MenuPageCountForItems(SinglePageMenuItemCount(kSafeMusicMenuItems));
	case kMenuPageSiWarningHud: return MenuPageCountForItems(SinglePageMenuItemCount(kSiWarningMenuItems));
	case kMenuPageWorldNamesColor: return MenuPageCountForItems(SinglePageMenuItemCount(kWorldNamesMenuItems));
	case kMenuPageChapStats: return MenuPageCountForItems(SinglePageMenuItemCount(kChapStatsMenuItems));
	case kMenuPageChapStatsSize: return MenuPageCountForItems(SinglePageMenuItemCount(kChapStatsSizeMenuItems));
	case kMenuPageChapStatsDisplay: return MenuPageCountForItems(SinglePageMenuItemCount(kChapStatsDisplayMenuItems));
	case kMenuPageChapStatsScoreHud: return MenuPageCountForItems(SinglePageMenuItemCount(kChapStatsScoreHudMenuItems));
	case kMenuPageElimHud: return ElimHudMenuPageCount();
	case kMenuPageTeamHealth: return TeamHealthMenuPageCount();
	case kMenuPageKillFeed: return KillFeedMenuPageCount();
	case kMenuPageNetGraphHud: return NetGraphHudMenuPageCount();
	case kMenuPageMemoryHud: return MemoryHudMenuPageCount();
	case kMenuPageAdrenalineHud: return AdrenalineHudMenuPageCount();
	case kMenuPageVoiceHud: return VoiceHudMenuPageCount();
	case kMenuPageUpgradeAmmoHud: return UpgradeAmmoHudMenuPageCount();
	case kMenuPageBwSelfHud: return BwSelfHudMenuPageCount();
	case kMenuPageMateLast: case kMenuPageMateLow: case kMenuPageMateSave:
		return MateAlertMenuPageCount();
	case kMenuPageWitchStartleHud: return WitchStartleHudMenuPageCount();
	case kMenuPageLaserRoundNotice: return LaserRoundNoticeMenuPageCount();
	case kMenuPageTankSpawnNotice: return TankSpawnNoticeMenuPageCount();
	case kMenuPageTankRockNotice: return TankRockNoticeMenuPageCount();
	case kMenuPageRouteProgressHud: return MenuPageCountForItems(SinglePageMenuItemCount(kRouteProgressHudMenuItems));
	case kMenuPageDirectorPhaseHud: return DirectorPhaseHudMenuPageCount();
	case kMenuPageKillStreakHud: return MenuPageCountForItems(SinglePageMenuItemCount(kKillStreakHudMenuItems));
	case kMenuPageSiPresenceHud: return SiPresenceHudMenuPageCount();
	case kMenuPageTankTargetHud: return TankTargetHudMenuPageCount();
	case kMenuPageDamageSourceHud: return DamageSourceHudMenuPageCount();
	case kMenuPageFriendlyFireHud: return FriendlyFireHudMenuPageCount();
	case kMenuPageSiAggroHud: return SiAggroHudMenuPageCount();
	case kMenuPageWitchRageHud: return WitchRageHudMenuPageCount();
	case kMenuPageBossDmgBoardHud: return BossDmgBoardHudMenuPageCount();
	case kMenuPageIgniteHud: return IgniteHudMenuPageCount();
	case kMenuPageWitchHpHud: return WitchHpHudMenuPageCount();
	case kMenuPageInteractHud: return InteractHudMenuPageCount();
	case kMenuPageDirectorHud: return DirectorHudMenuPageCount();
	case kMenuPageExtraAmmoHud: return ExtraAmmoHudMenuPageCount();
	case kMenuPageHazardHud: return HazardHudMenuPageCount();
	case kMenuPageShoveHud: return ShoveHudMenuPageCount();
	case kMenuPageTongueCutHud: return TongueCutHudMenuPageCount();
	case kMenuPageTabBoard: return MenuPageCountForItems(SinglePageMenuItemCount(kTabBoardMenuItems));
	case kMenuPageClientConvenience: return MenuPageCountForItems(ClientConvenienceMenuItemCount());
	case kMenuPageLocalListen: return MenuPageCountForItems(LocalListenMenuItemCount());
	case kMenuPageLocalBug: return MenuPageCountForItems((int)_countof(kLocalBugMenuItems));
	case kMenuPageLocalDirector: return MenuPageCountForItems((int)_countof(kLocalDirectorMenuItems));
	case kMenuPageSupplyScanHud: return MenuPageCountForItems(SinglePageMenuItemCount(kSupplyScanHudMenuItems));
	case kMenuPageForceCvar: return MenuPageCountForItems(ForceCvarMenuItemCount());
	case kMenuPageCrashGuard: return MenuPageCountForItems(CrashGuardMenuItemCount());
	case kMenuPageClearDecals: return MenuPageCountForItems(ClearDecalsMenuItemCount());
	case kMenuPageWModelScale: return MenuPageCountForItems(WModelScaleMenuItemCount());
	case kMenuPageSoundVolume: return SoundVolumeMenuPageCount();
	case kMenuPageLocalDebugCvars: return LocalDebugMenuPageCount(); // 由 9+3 描述表推导
	case kMenuPageSkeetoScript: return SkeetoScriptMenuPageCount();
	case kMenuPageParryFlash: return ParryFlashMenuPageCount();
	case kMenuPageSupplyScan: return SupplyScanMenuPageCount();
	case kMenuPageEscMenuUi: return MenuPageCountForItems((int)_countof(kEscUiSetupItems));
	case kMenuPageSupplyScanFilter: return SupplyScanFilterPageCount();
	case kMenuPageBackItems: return MenuPageCountForItems(ClientBackItemMenuItemCount());
	case kMenuPageCustomHudHub: return CustomHudMenuPageCount(); // 自定义 HUD 页数由顺序描述表推导
	case kMenuPageWorldHud: return WorldHudMenuPageCount(); // 世界 HUD 顺序、目标与分页共用 kWorldHudMenu
	case kMenuPageThrowLand: return MenuPageCountForItems(SinglePageMenuItemCount(kThrowLandMenuItems));
	case kMenuPageWorldTankPredict: return MenuPageCountForItems(SinglePageMenuItemCount(kWorldTankPredictMenuItems));
	case kMenuPageNecolaStartup: return MenuPageCountForItems(SinglePageMenuItemCount(kNecolaStartupMenuItems));
	case kMenuPageSurvivorGlow: return SurvivorGlowMenuPageCount(); // 人物与渲染项共用 9+9 描述表
	case kMenuPageCareerArchive: return CareerArchiveSectionCount();
	case kMenuPageStaticCrosshair: return MenuPageCountForItems((int)_countof(kStaticCrosshairMenuItems));
	case kMenuPageNavSupplies: case kMenuPageNavWeapons: return NavMenuPageCount(page);
	case kMenuPageAlarmCarGlow: return MenuPageCountForItems(AlarmCarGlowMenuCount());
	case kMenuPageClientPerf: return MenuPageCountForItems(ClientPerfMenuCount());
	case kMenuPageFreeCam: return MenuPageCountForItems((int)_countof(kFreeCamMenuItems));
	case kMenuPageFpb: return FpbMenuPageCount(kMenuPageFpb);
	case kMenuPageFpbDynamic: return FpbMenuPageCount(kMenuPageFpbDynamic);
	case kMenuPageFpbPos: return FpbMenuPageCount(kMenuPageFpbPos);
	default: return 1;   // 其余页都 ≤9（含 FPB 诊断页）
	}
}
void MenuSubSync() {
	if (g_menuPage != g_menuPagePrev) {
		g_menuPagePrev = g_menuPage;
		g_menuSub = 0;
		g_navMenuSel = NavMenuPageFirstSetting(g_menuPage, 0);
		g_radarMenuSel = RadarMenuSettingIndex(g_menuPage, 0, 0);
		if (g_menuPage == kMenuPageViewModel) ViewModelMenuSyncSubPage(g_menuSub);
	}
}


bool MainUiMenuDiscoveryOwnsFocus(HWND fg) { return MenuDiscoveryOwnsFocus(fg); }

bool MenuShellDiscoveryRequest(bool newSearch) {
	return MenuDiscoveryRequest(newSearch);
}

const wchar_t* BackgroundFitNameW(int fit) {
	switch (fit) {
	case -1: return UiText(UiId::Text_bb6be715, L"资源默认");
	case SKEETO_BG_CONTAIN: return UiText(UiId::Text_12ccf86c, L"Contain（完整显示）");
	case SKEETO_BG_STRETCH: return UiText(UiId::Text_d3515d48, L"Stretch（拉伸）");
	default: return UiText(UiId::Text_75d26a4f, L"Cover（填满裁剪）");
	}
}

void BackgroundCurrentNameW(wchar_t* out, int cap) {
	if (!out || cap <= 0) return;
	out[0] = 0;
	const char* name = SkeetoBackgroundCurrentName();
	if (!name || !name[0] || SkeetoBackgroundCount() == 0) {
		wcsncpy_s(out, cap, UiText(UiId::NoBackground, L"未发现背景"), _TRUNCATE);
		return;
	}
	int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, out, cap);
	if (n <= 0) MultiByteToWideChar(CP_ACP, 0, name, -1, out, cap);
	out[cap - 1] = 0;
}
void MainUiBackgroundCurrentNameW(wchar_t* out, int cap) { BackgroundCurrentNameW(out, cap); }
const wchar_t* MainUiBackgroundFitNameW(int fit) { return BackgroundFitNameW(fit); }


void MainUiMenuDiscoveryPump() { MenuDiscoveryPump(); }

bool MainUiBackgroundInstallGameUiHook() { return BackgroundInstallGameUiHook(); }
void MainUiBackgroundRemoveGameUiHook() { BackgroundRemoveGameUiHook(); }
bool MainUiBackgroundLocateGameUiPaint(HMODULE mod, void*** outSlot, uintptr_t* outPaint) {
	return BackgroundLocateGameUiPaint(mod, outSlot, outPaint);
}
void MainUiMenuPaintEngine() { MenuPaintEngine(); }
void MenuPaintCrashMark() { CrashMark(kBcMenu); }
void MainUiMenuPollPaintKeys() { MenuPollPaintKeys(); }
void MainUiMenuTick() { MenuTick(); }


void XhairTick();
void XhairNotifyChanged();

DWORD g_menuIgnoreOpenUntil = 0;
DWORD g_menuCmdStamp = 0;

static void MenuBumpHudScale(int* scale, int delta) {
	if (!scale) return;
	*scale = ClampAdd(*scale, delta, kHudScaleMin, kHudScaleMax);
	*scale = HudClampScale(*scale);
	SaveSettings();
}

void MenuBumpHudScaleBridge(int* scale, int delta) {
	MenuBumpHudScale(scale, delta);
}

bool MenuShiftHeldBridge() { return MenuShiftHeld(); }
bool MenuCtrlHeldBridge() { return MenuCtrlHeld(); }
int CycleWrapBridge(int v, int lo, int hi) { return CycleWrap(v, lo, hi); }

int ThrowLandCycleRefreshHz(int currentHz) {
	int next = 0;
	for (const int rate : kThrowRefreshRates) {
		if (rate > currentHz) {
			next = rate;
			break;
		}
	}
	return next;
}




int CmdArgC(const int* cmd) {
	if (!cmd) return 0;
	int n = cmd[0];
	if (n < 0 || n > 64) return 0;
	return n;
}
const char* CmdArg(const int* cmd, int i) {
	if (!cmd || i < 0 || i >= CmdArgC(cmd)) return "";
	const char** argv = (const char**)((const char*)cmd + 8 + 512 + 512);
	return argv[i] ? argv[i] : "";
}
// Console print for ConCommand callbacks. Do not ClientCmd("echo ..."): echo lacks
// FCVAR_CLIENTCMD_CAN_EXECUTE, so every skt_* reply becomes
// "FCVAR_CLIENTCMD_CAN_EXECUTE prevented running command: echo".
void ConEcho(const char* s) {
	if (!s || !s[0]) return;
	using MsgFn = void(__cdecl*)(const char*, ...);
	static MsgFn s_msg = nullptr;
	static bool s_tried = false;
	if (!s_tried) {
		s_tried = true;
		HMODULE tier0 = GetModuleHandleA("tier0.dll");
		if (tier0) {
			s_msg = (MsgFn)GetProcAddress(tier0, "Msg");
			if (!s_msg)
				s_msg = (MsgFn)GetProcAddress(tier0, "?ConMsg@@YAXPBDZZ");
		}
	}
	if (s_msg && IsExec((void*)s_msg)) {
		s_msg("%s\n", s);
		return;
	}
	Log("con: %s", s);
}



// autoexec.cfg can run before the normal Skeeto bootstrap reaches its final
// interface setup. Register only the lightweight cvar commands as soon as the
// client and ICvar are available; the full command set remains registered later.
static bool g_skeetoCvarCommandsReady = false;
static void RegisterSkeetoCvarCommands() {
	if (g_skeetoCvarCommandsReady || !g_cvar) return;
	void* primary = RegisterEngineCommand("skt_cvar", (void*)&SkCmd_Cvar,
		"Get or set a ConVar without sv_cheats: skt_cvar <name> [value]");
	if (!primary) return;
	RegisterEngineCommand("skeeto_cvar", (void*)&SkCmd_Cvar, "Alias of skt_cvar");
	g_skeetoCvarCommandsReady = true;
}


void CfgOvMenuScanPresets() { CfgOvScanPresets(); }
bool CfgOvMenuLoadCurrent() { return CfgOvLoadCurrent(); }
void CfgOvMenuApply(bool chapterEdge) { CfgOvApply(chapterEdge); }
bool CfgOvMenuCycle(int delta, bool applyNow) { return CfgOvCycle(delta, applyNow); }
void CfgOvMenuRestoreTouched() { CfgOvRestoreTouched(); }
bool CfgOvMenuSetById(const char* id, bool applyNow) { return CfgOvSetById(id, applyNow); }






// ESC UI: all panel access, visibility writes and native commands stay on Paint.
// Only a visible GameUI opening discovers panels (192 nodes / 6 levels).
// Native ownership lives in skeeto_escui_native.h; no Paint file IO/entity work.



#include "nativeui/skeeto_nativeui_commands.h"




static void RegisterSkeetoBackgroundVolumeConVar() {
	if (g_backgroundVolumeVar) return;
	g_backgroundVolumeVar = RegisterSkeetoOwnedIntConVar("skeeto_background_volume",
		"Global Skeeto MP4 background volume (0-100)", g_backgroundVolume, "100", 0, 100);
}

static void RegisterSkeetoAudioMixerConVars() {
	static_assert(kAudioMixerConVarCount + 1 <= kSkeetoOwnedConVarCapacity);
	static const char* const names[kAudioMixerConVarCount] = {
		"skeeto_audio_mixer_enabled",
		"skeeto_audio_gunfire_volume", "skeeto_audio_weapon_handling_volume",
		"skeeto_audio_melee_volume", "skeeto_audio_chainsaw_volume",
		"skeeto_audio_footstep_volume", "skeeto_audio_survivor_voice_volume",
		"skeeto_audio_special_infected_volume", "skeeto_audio_common_infected_volume",
		"skeeto_audio_tank_volume", "skeeto_audio_witch_volume",
		"skeeto_audio_explosion_volume", "skeeto_audio_throwable_volume",
		"skeeto_audio_ambient_volume", "skeeto_audio_ui_volume",
		"skeeto_audio_vehicle_volume", "skeeto_audio_item_volume",
		"skeeto_audio_script_cue_volume",
		"skeeto_audio_hit_sfx_volume",
		"skeeto_safe_music_volume",
		"skeeto_last_music_volume",
	};
	static const char* const help[kAudioMixerConVarCount] = {
		"Enable Skeeto Audio Mixer category processing (0-1)",
		"Skeeto gunfire volume (0-100)", "Skeeto weapon handling volume (0-100)",
		"Skeeto melee volume (0-100)", "Skeeto chainsaw volume (0-100)",
		"Skeeto footstep volume (0-100)", "Skeeto survivor voice volume (0-100)",
		"Skeeto special infected volume (0-100)", "Skeeto common infected volume (0-100)",
		"Skeeto Tank volume (0-100)", "Skeeto Witch volume (0-100)",
		"Skeeto explosion volume (0-100)", "Skeeto throwable volume (0-100)",
		"Skeeto ambient volume (0-100)", "Skeeto UI volume (0-100)",
		"Skeeto vehicle volume (0-100)", "Skeeto item volume (0-100)",
		"Skeeto ammo cue volume for dry fire, low ammo and magazine drops (0-100)",
		"Skeeto hit feedback SFX volume (0-100)",
		"Skeeto custom safe-room completion music volume (0-100)",
		"Skeeto last-survivor Rainie Love music volume (0-100)",
	};
	g_audioMixerVars[0] = RegisterSkeetoOwnedIntConVar(names[0], help[0],
		g_optClientSoundVolume ? 1 : 0, "0", 0, 1);
	for (int i = 1; i < kAudioMixerConVarCount; ++i) {
		int* value = AudioMixerPercentPtr(i);
		g_audioMixerVars[i] = RegisterSkeetoOwnedIntConVar(names[i], help[i],
			value ? *value : 100, "100", 0, 100);
	}
}

static void PumpSkeetoOwnedConVars() {
	static bool registered = false;
	if (registered || !g_run.load(std::memory_order_relaxed) || !SkeetoOwnedConVarsReady()) return;
	registered = true;
	RegisterSkeetoBackgroundVolumeConVar();
	RegisterSkeetoAudioMixerConVars();
}




























bool LocalBugTeleport() {
	if (!ListenDetectHost() || !g_optLocalBug) return false;
	float x = 0.f, y = 0.f, z = 0.f;
	if (!skeeto_nav::BugNearestPoint(&x, &y, &z)) return false;
	auto dot = [](char* out, int cap, float v) {
		if (cap < 2) return;
		const bool neg = v < 0.f;
		if (neg) v = -v;
		int whole = (int)v;
		int frac = (int)((v - (float)whole) * 100.f + 0.5f);
		if (frac >= 100) { frac -= 100; ++whole; }
		snprintf(out, (size_t)cap, "%s%d.%02d", neg ? "-" : "", whole, frac);
	};
	char xs[24]{}, ys[24]{}, zs[24]{}, cmd[384]{};
	dot(xs, (int)sizeof xs, x);
	dot(ys, (int)sizeof ys, y);
	dot(zs, (int)sizeof zs, z);
	int cheatN = 0;
	float cheatF = 0.f;
	void* cheat = CvarFind("sv_cheats");
	const bool cheatsOn = cheat && CvarReadPair(cheat, &cheatN, &cheatF) && cheatF >= 0.5f;
	if (cheatsOn)
		snprintf(cmd, sizeof cmd,
			"setpos %s %s %s; script GetListenServerHost().SetVelocity(Vector(0,0,0))",
			xs, ys, zs);
	else
		snprintf(cmd, sizeof cmd,
			"sv_cheats 1; setpos %s %s %s; script GetListenServerHost().SetVelocity(Vector(0,0,0)); sv_cheats 0",
			xs, ys, zs);
	EngClientCmdUnrestricted(cmd);
	return true;
}












void TankSpawnNoticeClear() {
	TankNoticeResetFlashes();
}




// VoiceHud runtime → skeeto_voice_hud.cpp

// KillFeed runtime → skeeto_killfeed_mod.cpp

// MateAlert state → skeeto_mate_alert.cpp

int HudReadEntityIntOr(void* e, int off, int dflt) {
	if (!e || off < 0 || off > 0x4000) return dflt;
	const int* p = (const int*)((const uint8_t*)e + off);
	return PtrCommitted(p) ? *p : dflt;
}



// MateAlert runtime → skeeto_mate_alert.cpp

// TankSpawn/Horde notice → skeeto_tank_notice_hud.cpp




// DirectorPhaseHudReset/Sample → skeeto_director_phase_hud.cpp


// RouteProgressHudPaint → skeeto_route_progress_hud.cpp

// DirectorPhaseHudPaint → skeeto_director_phase_hud.cpp

// KillStreakHudEnsureFonts → skeeto_killstreak_hud.cpp

// KillStreakHudPaint → skeeto_killstreak_hud.cpp




// =============================================================================
// Xhair — layered Win32 overlay on its own UI thread. HUD bake is unused fallback.
// XhairTick is not a place to add Paint work. No SetForegroundWindow from workers.
// =============================================================================
static bool CiChannelOn();
bool EntReadable(void* e);
const char* EntNetClassName(int i);
bool IsCommonInfectedClass(const char* name);
bool LocalEyePos(float* outEye);
void AngleVectors(float pitch, float yaw, float* forward);



// Retail x86 client.dll C0A8E1E8...EEB4AF1F:
// UpdateAddonModels RVA 0x2266D0 (__thiscall, no stack arguments), called from
// ClientThink and teardown; CreateAddonModel RVA 0x226300 handles eight slots.
// Weapon ID/name table RVA 0x6E3968 confirms the consumable IDs below. Slots
// 5/6/7 are tongue / defib without paddles / carried dieselcan respectively.
static int ClientUxBackItemCategory(int weaponId) {
	using Category = ClientBackItemCategory;
	switch (weaponId) {
	case 15: case 23: return (int)Category::Medicine;
	case 12: case 24: return (int)Category::Medical;
	case 13: case 14: case 25: return (int)Category::Throwables;
	default: return -1; // Unknown items keep the original display.
	}
}

static unsigned ClientUxFilterAddonBits(unsigned bits, const int* weaponIds) {
	if (g_optClientBackItemHidden[(int)ClientBackItemCategory::Tongue]) bits &= ~(1u << 5);
	if (g_optClientBackItemHidden[(int)ClientBackItemCategory::Medical]) bits &= ~(1u << 6);
	for (int slot = 0; slot < 5; ++slot) {
		if (!(bits & (1u << slot))) continue;
		const int category = ClientUxBackItemCategory(weaponIds[slot]);
		if (category >= 0 && g_optClientBackItemHidden[category]) bits &= ~(1u << slot);
	}
	return bits;
}

static void __fastcall Hooked_ClientUxUpdateAddons(void* self, void*) {
	// The engine owns self for this call. Never retain it across frames/maps.
	// Other threads bypass before reading game-thread-owned options or counters.
	if (GetCurrentThreadId() != g_paintTid) {
		g_clientAddonWrongThread.fetch_add(1, std::memory_order_relaxed);
		g_origClientAddonUpdate(self);
		return;
	}
	++g_clientAddonCalls;
	if (!g_run.load(std::memory_order_relaxed) || !g_optClientHideBackItems
		|| g_clientAddonFailed || !SkeetoFeaturesOn()) {
		g_origClientAddonUpdate(self);
		return;
	}
	int team;
	struct AddonInput { unsigned bits; int weapons[5]; } input;
	// One team read and one 24-byte input read; guarded faults go to memprobe.
	if (!EntRead(self, g_offTeam, &team) || (team != 2 && team != 3)
		|| !EntReadBlock(self, kClientAddonBitsOffset, &input, sizeof(input))) {
		g_origClientAddonUpdate(self);
		return;
	}
	const unsigned filtered = team == 2 ? ClientUxFilterAddonBits(input.bits, input.weapons)
		: (g_optClientBackItemHidden[(int)ClientBackItemCategory::Tongue] ? input.bits & ~(1u << 5) : input.bits);
	if (filtered == input.bits || !EntWrite(self, kClientAddonBitsOffset, filtered)) {
		g_origClientAddonUpdate(self);
		return;
	}
	++g_clientAddonFiltered;
	// Native update deletes unwanted addons and creates only wanted ones. Restore
	// the received mask even if upstream raises; do not swallow its exception.
	__try {
		g_origClientAddonUpdate(self);
	} __finally {
		if (!EntWrite(self, kClientAddonBitsOffset, input.bits)) g_clientAddonFailed = true;
	}
}

static void ClientUxBackItemsPump() {
	// Paint/game thread only. One scan on first enable; never scan entities.
	// One reusable 16-byte trampoline lives until process exit (DLL pinned).
	if (g_clientAddonFailed) return;
	const bool wanted = g_optClientHideBackItems && g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
	if (wanted == g_clientAddonHooked) return;
	if (!g_paintTid || GetCurrentThreadId() != g_paintTid) return;
	if (g_offTeam < 0 || g_offClientAddonBits < 0 || g_offClientAddonWeapons < 0) return;
	if (!g_clientAddonTarget) {
		uintptr_t hits[2]{};
		const int count = CountPat("client.dll", "55 8B EC 83 EC 10 53 56 57 8B F9 8B 0D ? ? ? ? 8B 01 8B 50 68", hits, 2);
		uint8_t code[0x187]{};
		static const uint8_t maskRead[] = {0x8B, 0x97, 0x80, 0x18, 0, 0};
		static const uint8_t idsRead[] = {0x8B, 0x94, 0x8F, 0x84, 0x18, 0, 0};
		if (count != 1 || g_offClientAddonBits != kClientAddonBitsOffset
			|| g_offClientAddonWeapons != kClientAddonWeaponsOffset
			|| !skmem::Copy(code, (void*)hits[0], sizeof(code))
			|| memcmp(code + 0xFB, maskRead, sizeof(maskRead))
			|| memcmp(code + 0x180, idsRead, sizeof(idsRead))) {
			g_clientAddonFailed = true;
			Log("back items: incompatible addon update interface (signature matches=%d)", count);
			return;
		}
		auto* target = (uint8_t*)hits[0];
		auto* tramp = (uint8_t*)VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
		if (!tramp) {
			g_clientAddonFailed = true;
			Log("back items: trampoline allocation failed");
			return;
		}
		// Six complete instructions bytes: push ebp; mov ebp,esp; sub esp,0x10.
		memcpy(tramp, code, 6);
		tramp[6] = 0xE9;
		const uint32_t back = (uint32_t)((uintptr_t)(target + 6) - (uintptr_t)(tramp + 11));
		memcpy(tramp + 7, &back, sizeof(back));
		FlushInstructionCache(GetCurrentProcess(), tramp, 11);
		HMODULE pinned = nullptr;
		if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
			(LPCSTR)&Hooked_ClientUxUpdateAddons, &pinned)) {
			VirtualFree(tramp, 0, MEM_RELEASE);
			g_clientAddonFailed = true;
			Log("back items: unable to keep detour code resident");
			return;
		}
		g_origClientAddonUpdate = (ClientAddonUpdateFn)tramp;
		g_clientAddonTarget = target;
		g_clientAddonPatch[0] = 0xE9;
		const uint32_t jump = (uint32_t)((uintptr_t)&Hooked_ClientUxUpdateAddons - (uintptr_t)(target + 5));
		memcpy(g_clientAddonPatch + 1, &jump, sizeof(jump));
		g_clientAddonPatch[5] = 0x90;
	}
	const auto* orig = (const uint8_t*)g_origClientAddonUpdate;
	// Preserve any later third-party detour; never overwrite an unknown entry.
	if (memcmp(g_clientAddonTarget, g_clientAddonHooked ? g_clientAddonPatch : orig, 6)) {
		g_clientAddonFailed = true;
		Log("back items: addon update entry changed by another hook");
		return;
	}
	DWORD old = 0, tmp = 0;
	if (!VirtualProtect(g_clientAddonTarget, 6, PAGE_EXECUTE_READWRITE, &old)) {
		g_clientAddonFailed = true;
		Log("back items: addon update entry protection failed");
		return;
	}
	memcpy(g_clientAddonTarget, wanted ? g_clientAddonPatch : orig, 6);
	FlushInstructionCache(GetCurrentProcess(), g_clientAddonTarget, 6);
	VirtualProtect(g_clientAddonTarget, 6, old, &tmp);
	g_clientAddonHooked = wanted;
}


// Skeeto particle manifest extension. Let the engine build its normal manifest
// first, then ask its own internal parser to append one Skeeto-owned manifest to
// that same list. It never replaces particles/particles_manifest.txt and never
// enumerates arbitrary PCFs. On the Necola track we chain its already-installed
// detour, so both platforms load the same Skeeto manifest without two hooks
// competing for the original client function.
static constexpr int kSkeetoParticleManifestPatchBytes = 6; // whole x86 instructions
static constexpr const char* kSkeetoParticleManifestGlob = "particles/skeeto_*.txt";

static bool SkeetoParticleManifestWrite(uint8_t* dst, const uint8_t* src, int n) {
	if (!dst || !src || n <= 0 || n > kSkeetoParticleManifestPatchBytes || !PtrCommitted(dst))
		return false;
	DWORD old = 0, tmp = 0;
	if (!VirtualProtect(dst, (SIZE_T)n, PAGE_EXECUTE_READWRITE, &old)) return false;
	memcpy(dst, src, (size_t)n);
	FlushInstructionCache(GetCurrentProcess(), dst, (SIZE_T)n);
	VirtualProtect(dst, (SIZE_T)n, old, &tmp);
	return true;
}

static bool SkeetoParticleManifestBuildTrampoline() {
	if (g_skeetoParticleManifestTrampoline) return true;
	if (!g_skeetoParticleManifestTarget) return false;
	uint8_t* tramp = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE,
		PAGE_EXECUTE_READWRITE);
	if (!tramp) return false;
	if (g_skeetoParticleManifestChainTarget) {
		// Necola's original entry has already become "jmp NecolaDetour". Rebuild
		// that one jump for the trampoline. Calling this trampoline therefore
		// executes Necola in full and returns to our detour, without decoding or
		// patching any instruction in Necola itself.
		const intptr_t chainRel = (intptr_t)g_skeetoParticleManifestChainTarget
			- (intptr_t)(tramp + 5);
		const int32_t chainRel32 = (int32_t)chainRel;
		if ((intptr_t)chainRel32 != chainRel) {
			VirtualFree(tramp, 0, MEM_RELEASE);
			return false;
		}
		tramp[0] = 0xE9;
		memcpy(tramp + 1, &chainRel32, sizeof(chainRel32));
		FlushInstructionCache(GetCurrentProcess(), tramp, 5);
		g_skeetoParticleManifestTrampoline = tramp;
		g_origSkeetoParticleManifest = (ParticleManifestFn)tramp;
		return true;
	}
	memcpy(tramp, g_skeetoParticleManifestOriginal, kSkeetoParticleManifestPatchBytes);
	tramp[kSkeetoParticleManifestPatchBytes] = 0xE9;
	// Resume after the six complete instructions bytes copied above. Jumping to
	// the patched entry would re-enter our detour and recurse until stack overflow.
	const intptr_t rel = (intptr_t)(g_skeetoParticleManifestTarget
		+ kSkeetoParticleManifestPatchBytes)
		- (intptr_t)(tramp + kSkeetoParticleManifestPatchBytes + 5);
	const int32_t rel32 = (int32_t)rel;
	if ((intptr_t)rel32 != rel) {
		VirtualFree(tramp, 0, MEM_RELEASE);
		return false;
	}
	memcpy(tramp + kSkeetoParticleManifestPatchBytes + 1, &rel32, sizeof(rel32));
	FlushInstructionCache(GetCurrentProcess(), tramp, kSkeetoParticleManifestPatchBytes + 5);
	g_skeetoParticleManifestTrampoline = tramp;
	g_origSkeetoParticleManifest = (ParticleManifestFn)tramp;
	return true;
}

static void __cdecl Hooked_SkeetoParticleManifest(void* list) {
	ParticleManifestFn original = g_origSkeetoParticleManifest;
	if (original) original(list);

	// This flag is latched only while the process boots. Toggling the menu later
	// changes the next launch, because Source has no safe unregister operation
	// for already parsed PCF libraries.
	if (!g_skeetoParticleManifestBootEnabled || !list || !g_loadSkeetoParticleManifestFile)
		return;
	// This is the exact client-side parser call Necola uses after GetParticleManifest.
	// It executes on the engine's manifest-building thread, not on Paint/worker.
	struct AppendCtx {
		void* list;
		ParticleManifestFileFn parser;
		int appended;
	};
	AppendCtx ctx{ list, g_loadSkeetoParticleManifestFile, 0 };
	auto appendOne = [](const char* filename, void* opaque) {
		auto* c = (AppendCtx*)opaque;
		if (!c || !c->list || !c->parser || !filename || !filename[0]) return;
		char path[260]{};
		snprintf(path, sizeof(path), "particles/%s", filename);
		c->parser(c->list, path);
		++c->appended;
	};
	const int found = DlcForEachGameGlobLimited(kSkeetoParticleManifestGlob,
		g_skeetoParticleManifestLimit, appendOne, &ctx);
	if (found <= 0) {
		if (!g_skeetoParticleManifestInjected)
			Log("particle platform: no manifest matching %s", kSkeetoParticleManifestGlob);
		g_skeetoParticleManifestInjected = true;
		return;
	}
	Log("particle platform: appended %d manifest(s) matching %s", ctx.appended,
		kSkeetoParticleManifestGlob);
	g_skeetoParticleManifestInjected = true;
}

static bool SkeetoParticleManifestPointerInModule(const void* p, HMODULE module) {
	if (!p || !module) return false;
	auto* dos = (const IMAGE_DOS_HEADER*)module;
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
	auto* nt = (const IMAGE_NT_HEADERS*)((const uint8_t*)module + dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.SizeOfImage == 0) return false;
	const uintptr_t base = (uintptr_t)module;
	const uintptr_t addr = (uintptr_t)p;
	return addr >= base && addr < base + (uintptr_t)nt->OptionalHeader.SizeOfImage;
}

static void InstallSkeetoParticleManifestHook() {
	if (!SkeetoParticlePlatformEffectiveEnabled() || g_skeetoParticleManifestHookInstalled
		|| g_skeetoParticleManifestInstallRefused) return;
	if (!GetModuleHandleA("client.dll")) return;

	static const char* kManifestPat =
		"55 8B EC 8B 45 08 68 ?? ?? ?? ?? 50 E8 ?? ?? ?? ?? 83 C4 08 5D C3";
	// The first five bytes are replaced by Necola's E9 detour. The rest remains
	// original, so this is still a unique, version-specific way to recover the
	// exact client entry without scanning Necola code.
	static const char* kManifestTailPat =
		"?? ?? ?? ?? ?? 08 68 ?? ?? ?? ?? 50 E8 ?? ?? ?? ?? 83 C4 08 5D C3";
	static const char* kManifestFilePat =
		"55 8B EC 83 EC 14 6A 2C E8 ?? ?? ?? ?? 83 C4 04 85 C0 74 14 8B 4D 0C 6A";
	uintptr_t manifestHits[2]{};
	uintptr_t fileHits[2]{};
	const int manifestCount = CountPat("client.dll",
		g_dbgNecolaOrig ? kManifestTailPat : kManifestPat, manifestHits, 2);
	const int fileCount = CountPat("client.dll", kManifestFilePat, fileHits, 2);
	if (manifestCount != 1 || fileCount != 1) {
		g_skeetoParticleManifestInstallRefused = true;
		Log("particle platform: signature refused manifest=%d parser=%d", manifestCount, fileCount);
		return;
	}
	uint8_t* target = (uint8_t*)manifestHits[0];
	if (!IsExec((void*)fileHits[0])) {
		g_skeetoParticleManifestInstallRefused = true;
		Log("particle platform: manifest parser is not executable; skip hook");
		return;
	}
	if (!target || !IsExec(target)) {
		g_skeetoParticleManifestInstallRefused = true;
		Log("particle platform: manifest entry is not executable; skip hook");
		return;
	}

	g_skeetoParticleManifestChainTarget = nullptr;
	if (g_dbgNecolaOrig) {
		// Wait for Necola's own startup worker to finish its supported hook. It is
		// intentionally not patched until that E9 exists.
		if (target[0] != 0xE9) return;
		int32_t existingRel = 0;
		memcpy(&existingRel, target + 1, sizeof(existingRel));
		uint8_t* necolaDetour = target + 5 + existingRel;
		HMODULE necola = g_necolaRuntime;
		if (!IsExec(necolaDetour) || !SkeetoParticleManifestPointerInModule(necolaDetour, necola)) {
			g_skeetoParticleManifestInstallRefused = true;
			Log("particle platform: existing manifest detour is not Necola; skip chain");
			return;
		}
		g_skeetoParticleManifestChainTarget = necolaDetour;
	} else if (target[0] != 0x55 || target[1] != 0x8B || target[2] != 0xEC
		|| target[3] != 0x8B || target[4] != 0x45 || target[5] != 0x08) {
		g_skeetoParticleManifestInstallRefused = true;
		Log("particle platform: manifest prologue changed; skip hook");
		return;
	}

	g_skeetoParticleManifestTarget = target;
	memcpy(g_skeetoParticleManifestOriginal, target, kSkeetoParticleManifestPatchBytes);
	if (!SkeetoParticleManifestBuildTrampoline()) {
		g_skeetoParticleManifestInstallRefused = true;
		Log("particle platform: trampoline allocation/range failed");
		return;
	}
	const intptr_t rel = (intptr_t)&Hooked_SkeetoParticleManifest - (intptr_t)(target + 5);
	const int32_t rel32 = (int32_t)rel;
	if ((intptr_t)rel32 != rel) {
		g_skeetoParticleManifestInstallRefused = true;
		Log("particle platform: detour target out of range");
		return;
	}
	uint8_t patch[kSkeetoParticleManifestPatchBytes] = { 0xE9, 0, 0, 0, 0, 0x90 };
	memcpy(patch + 1, &rel32, sizeof(rel32));
	// The target may run as soon as the jump becomes visible.  Publish all state
	// it needs first, so that first invocation cannot fall through without
	// appending the Skeeto manifest.
	g_loadSkeetoParticleManifestFile = (ParticleManifestFileFn)fileHits[0];
	g_skeetoParticleManifestBootEnabled = true;
	if (!SkeetoParticleManifestWrite(target, patch, kSkeetoParticleManifestPatchBytes)) {
		g_skeetoParticleManifestBootEnabled = false;
		g_loadSkeetoParticleManifestFile = nullptr;
		g_skeetoParticleManifestInstallRefused = true;
		Log("particle platform: failed to write manifest detour");
		return;
	}
	g_skeetoParticleManifestHookInstalled = true;
	Log("particle platform: %s hook installed manifest=%p parser=%p",
		g_skeetoParticleManifestChainTarget ? "Necola chain" : "standalone",
		(void*)target, (void*)fileHits[0]);
}

// Recv only reads the Paint snapshot; no engine calls on the producer path.
bool FeedbackLocalSurvivorActive() {
	return g_paintInGame.load(std::memory_order_relaxed)
		&& !g_paintLoading.load(std::memory_order_relaxed)
		&& g_dbgLocalEnt.load(std::memory_order_relaxed) > 0
		&& g_dbgLifeState.load(std::memory_order_relaxed) == 0
		&& g_dbgLocalTeam.load(std::memory_order_relaxed) == 2
		&& g_dbgObsMode.load(std::memory_order_relaxed) == 0;
}
// Recv proxy / game events may enqueue; Paint drains. Keep enqueue/drain atomic.
CRITICAL_SECTION g_fxHpCs;
static bool g_fxHpCsInit = false;
void FxHpCsEnsure() {
	if (g_fxHpCsInit) return;
	InitializeCriticalSection(&g_fxHpCs);
	g_fxHpCsInit = true;
}





// Corpse filter for gun-hit. Never apply player m_lifeState to Infected (wrong offset > no CI hits).
__declspec(noinline) bool EntReadable(void* e) {
	return skmem::ProbeAt(e, (uintptr_t)_ReturnAddress());
}

const char* EntNetClassName(int i) {
	if (i <= 0 || i >= 2048) return nullptr;
	void* net = EntNetworkable(i);
	if (!net || !IfaceAlive(net)) return nullptr;
	using Fn = ClientClass*(__thiscall*)(void*);
	auto fn = (Fn)VGet(net, 1);
	if (!fn || !IsExec((void*)fn)) return nullptr;
	__try {
		ClientClass* cc = fn(net);
		return (cc && PtrCommitted(cc) && cc->name && PtrCommitted(cc->name)) ? cc->name : nullptr;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		// The class method itself faulted: count it (skeeto_memprobe "guarded faults") so it is
		// distinguishable from "not the class we want".
		skmem::NoteFault((uintptr_t)_ReturnAddress());
		return nullptr;
	}
}

bool IsCommonInfectedClass(const char* name) {
	if (!name || !name[0]) return false;
	if (!_stricmp(name, "Infected") || !_stricmp(name, "Witch"))
		return true;
	if (!_stricmp(name, "C_Infected") || !_stricmp(name, "C_Witch"))
		return true;
	return false;
}

bool IsWitchClass(const char* name) {
	if (!name || !name[0]) return false;
	return !_stricmp(name, "Witch") || !_stricmp(name, "C_Witch");
}



// SpotlightVision nest lives in skeeto_spotlight.cpp



bool CkptZombieKillsReady() {
	return g_offCkptZombieKills >= 0 && g_offCkptZombieKills <= 0x4000;
}

static bool CkptReadIntField(void* e, int off, int* out) {
	if (!e || !out || off < 0 || off > 0x4000) return false;
	int* p = (int*)((uint8_t*)e + off);
	if (!PtrCommitted(p)) return false;
	*out = *p;
	return *out >= 0 && *out <= 1000000;
}

bool CkptReadZombieKills(void* e, int out[kCkptZkN]) {
	if (!CkptZombieKillsReady() || !e || !out) return false;
	for (int i = 0; i < kCkptZkN; ++i) {
		int* p = (int*)((uint8_t*)e + g_offCkptZombieKills + i * 4);
		if (!PtrCommitted(p)) return false;
		out[i] = *p;
		if (out[i] < 0 || out[i] > 1000000) return false;
	}
	return true;
}





// KillStreakIsSpecialName → skeeto_killstreak_hud.cpp

// KillStreakHudOnSpecialDeath → skeeto_killstreak_hud.cpp

void SkeetoOnLocalShotReverb() {
	ScriptExtrasOnLocalShot();
}

static bool FpbLocalOnLadder() {
	return ScriptExtrasLocalOnLadder();
}

bool CmdLineHasFlag(const char* flag) {
	if (!flag || !flag[0]) return false;
	const char* cmd = GetCommandLineA();
	if (!cmd || !cmd[0]) return false;
	const size_t n = strlen(flag);
	for (const char* p = cmd; *p; ++p) {
		if (_strnicmp(p, flag, n) != 0) continue;
		const char next = p[n];
		const bool boundary =
			 next == 0 || next == ' ' || next == '\t' || next == '\r' || next == '\n';
		if (!boundary) continue;
		if (p > cmd) {
			const char prev = p[-1];
			if (prev != ' ' && prev != '\t' && prev != '"')
				continue;
		}
		return true;
	}
	return false;
}

static void UiLanguageInit() {
	// Startup worker, before hooks. Win32 arguments only; no engine interfaces.
	int argc = 0;
	LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (argv) {
		for (int i = 1; i + 1 < argc; ++i) {
			if (_wcsicmp(argv[i], L"-language") != 0) continue;
			g_uiAutoEnglish = _wcsicmp(argv[i + 1], L"english") == 0;
			g_uiLanguageReady = true;
			break;
		}
		LocalFree(argv);
	}
	MenuShellLanguagePublish();
}

static int CmdLineOverride01(const wchar_t* flag) {
	if (!flag || !flag[0]) return -1;
	int argc = 0;
	LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (!argv) return -1;
	int value = -1;
	for (int i = 1; i < argc; ++i) {
		if (_wcsicmp(argv[i], flag) != 0) continue;
		if (i + 1 < argc && !wcscmp(argv[i + 1], L"1")) value = 1;
		else if (i + 1 < argc && !wcscmp(argv[i + 1], L"0")) value = 0;
		else value = -2; // present but invalid: fall back to the saved menu setting
		break;
	}
	LocalFree(argv);
	return value;
}

static int CmdLineParticlePlatformOverride() {
	return CmdLineOverride01(L"-skeeto_particle_platform");
}

static bool LaunchOverrideEnabled(int overrideValue, bool saved) {
	return overrideValue >= 0 ? overrideValue != 0 : saved;
}

static LPTOP_LEVEL_EXCEPTION_FILTER g_prevCrashFilter = nullptr;

static bool PtrInModule(void* addr, HMODULE mod) {
	if (!addr || !mod) return false;
	const auto base = (uintptr_t)mod;
	auto dos = (IMAGE_DOS_HEADER*)base;
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
	auto nt = (IMAGE_NT_HEADERS*)(base + (DWORD)dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
	const auto p = (uintptr_t)addr;
	return p >= base && p < base + nt->OptionalHeader.SizeOfImage;
}

static bool CrashLooksLikeOurs(EXCEPTION_POINTERS* ep) {
	if (!ep || !ep->ExceptionRecord || !g_self) return false;
	if (PtrInModule(ep->ExceptionRecord->ExceptionAddress, g_self))
		return true;
	CONTEXT* ctx = ep->ContextRecord;
	if (!ctx) return false;
	if (PtrInModule((void*)(uintptr_t)ctx->Eip, g_self))
		return true;
	uintptr_t ebp = (uintptr_t)ctx->Ebp;
	for (int i = 0; i < 32; ++i) {
		if (ebp < 0x10000 || (ebp & 3)) break;
		MEMORY_BASIC_INFORMATION mbi{};
		if (!VirtualQuery((void*)ebp, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT)
			break;
		uintptr_t ret = *(uintptr_t*)(ebp + 4);
		if (PtrInModule((void*)ret, g_self))
			return true;
		uintptr_t next = *(uintptr_t*)ebp;
		if (next <= ebp) break;
		ebp = next;
	}
	return false;
}

static const char* CrashBcName(int bc) {
	switch (bc) {
	case kBcPaint: return "HUD paint";
	case kBcEvent: return "game event";
	case kBcHit: return "hit feedback";
	case kBcLevelInit: return "map load";
	case kBcXhair: return "crosshair";
	case kBcWorker: return "worker tick";
	case kBcSettings: return "settings";
	case kBcMenu: return "menu";
	default: return "idle";
	}
}

static LONG WINAPI SkeetoCrashFilter(EXCEPTION_POINTERS* ep) {
	static volatile LONG s_in = 0;
	if (InterlockedCompareExchange(&s_in, 1, 0) != 0)
		return EXCEPTION_CONTINUE_SEARCH;
	const DWORD code = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionCode : 0;
	const bool skip = (code == EXCEPTION_BREAKPOINT || code == EXCEPTION_SINGLE_STEP
		|| code == 0x40010006UL || code == 0x406D1388UL);
	const bool ours = !skip && CrashLooksLikeOurs(ep);
	// A crash outside Skeeto gets at most three extra lines (faulting module and offset), only
	// while logging is on and never on a stack overflow. The EBP walk inside CrashLooksLikeOurs
	// (at most 32 frames, one VirtualQuery each) still runs for every crash, stack overflow
	// included: it is the same bounded walk the pre-P0 code used. Only the old unbounded
	// stack-word scan was removed.
	static volatile LONG s_foreignLogged = 0;
	const bool foreign = !skip && !ours && g_log && code != 0xC00000FDu
		&& InterlockedIncrement(&s_foreignLogged) <= 3;
	if (ours || foreign) {
		void* at = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionAddress : nullptr;
		const uintptr_t base = (uintptr_t)g_self;
		const uintptr_t rva = (at && base && (uintptr_t)at >= base) ? ((uintptr_t)at - base) : 0;
		const DWORD tid = GetCurrentThreadId();
		char tail[96];
		tail[0] = 0;
		if (foreign && at) {
			char mod[48] = "?";
			uintptr_t modOff = 0;
			HMODULE hm = nullptr;
			if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
					(LPCSTR)at, &hm) && hm) {
				char path[MAX_PATH];
				path[0] = 0;
				const DWORD n = GetModuleFileNameA(hm, path, MAX_PATH);
				path[MAX_PATH - 1] = 0;
				if (n) {
					const char* leaf = strrchr(path, '\\');
					strncpy_s(mod, leaf ? leaf + 1 : path, _TRUNCATE);
				}
				modOff = (uintptr_t)at - (uintptr_t)hm;
			}
			sprintf_s(tail, " foreign=%s+0x%X", mod, (unsigned)modOff);
		}
		Log("crash filter code=0x%08X tid=%lu paintTid=%lu gameThread=%d at=%p rva=+0x%X bc=%s%s",
			code, (unsigned long)tid, (unsigned long)g_paintTid,
			(g_paintTid && tid == g_paintTid) ? 1 : 0,
			at, (unsigned)rva, CrashBcName(g_crashBc.load(std::memory_order_relaxed)),
			tail);
		if (g_log) fflush(g_log);
	}
	if (g_prevCrashFilter)
		return g_prevCrashFilter(ep);
	return EXCEPTION_CONTINUE_SEARCH;
}

static void CrashInstallFilter() {
	static bool s_done = false;
	if (s_done) return;
	s_done = true;
	g_prevCrashFilter = SetUnhandledExceptionFilter(&SkeetoCrashFilter);
	Log("crash filter installed prev=%p", (void*)g_prevCrashFilter);
}

void SkeetoGameRoot(char* out, size_t n) {
	out[0] = 0;
	if (!g_self || n < 8) return;
	wchar_t root[SKT_PATH_CAP]{};
	if (SktModuleRoot(g_self, false, root))
		WideCharToMultiByte(CP_ACP, 0, root, -1, out, (int)n, nullptr, nullptr);
}

static DWORD WINAPI MainThread(LPVOID) {
	if (!SktBootstrapPinOwner()) { g_run = false; SktBootstrapAbandon(); return 0; }
	g_clientUiStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (!g_clientUiStopEvent) ++g_clientUiWaitFaults; // No UI/input threads start without a wakeable stop.
	SktBootstrapMark(SKT_BOOT_WORKER);
	wchar_t bootRoot[SKT_PATH_CAP]{};
	if (!SktModuleRoot(g_self, false, bootRoot)) { g_run = false; SktBootstrapMark(SKT_BOOT_FAILED); return 0; }
	SktProbe(bootRoot, "core", "worker-start");
	ViewModelIoSetRoot(bootRoot);
	SktJoinPath(bootRoot, L"left4dead2\\skeeto\\fpb\\profiles.ini", g_fpbPath);
	EscUiConfigStartupLoad(bootRoot); // Win32-only, before ready; missing document creates no directory.
	ResolveGameDir();
	LoadSettings(); // Read the saved startup policy before native Necola can run.
	const auto settingsFailure = SkeetoSettingsFirstRegistrationFailure();
	if (settingsFailure.reason) {
		char event[160]{};
		snprintf(event, sizeof(event), "settings-save-disabled: %s (%s)", settingsFailure.module, settingsFailure.reason);
		OutputDebugStringA(event);
		SktProbe(bootRoot, "core", event);
	}
	FpbLoadProfiles(); // Per-MOD body calibration; independent of skeeto_setting.ini.
	g_necolaCmdOverride = CmdLineOverride01(L"-skeeto_necola");
	g_pluginPlatformCmdOverride = CmdLineOverride01(L"-skeeto_plugin_platform");
	const bool necolaAtLaunch = LaunchOverrideEnabled(g_necolaCmdOverride, g_optNecolaAutoload);
	const bool pluginPlatformAtLaunch = LaunchOverrideEnabled(g_pluginPlatformCmdOverride, g_optPluginPlatform);
	HMODULE hOrig = SktFindNativeNecola(bootRoot, necolaAtLaunch);
	g_necolaRuntime = hOrig;
	g_dbgNecolaOrig = (hOrig != nullptr);
	SktProbe(bootRoot, "core", hOrig ? "native-necola-present"
		: necolaAtLaunch ? "native-necola-absent" : "native-necola-autoload-disabled");

	const bool hideSkeeto = CmdLineHasFlag("-hide_skeeto");
	if (hideSkeeto) {
		SktBootstrapMark(SKT_BOOT_HIDDEN);
		SktProbe(bootRoot, "core", "hidden");
		return 0;
	}

	memset(g_localAirHitAt, 0, sizeof(g_localAirHitAt));
	g_debugLogLaunch = CmdLineHasFlag("-skeeto_debug");
	LogOpenIfEnabled();
	if (g_necolaCmdOverride == -2)
		Log("necola autoload: invalid -skeeto_necola value; using saved=%d", g_optNecolaAutoload ? 1 : 0);
	else if (g_necolaCmdOverride >= 0)
		Log("necola autoload: command-line override=%d saved=%d", g_necolaCmdOverride, g_optNecolaAutoload ? 1 : 0);
	if (g_pluginPlatformCmdOverride == -2)
		Log("plugin platform: invalid -skeeto_plugin_platform value; using saved=%d", g_optPluginPlatform ? 1 : 0);
	else if (g_pluginPlatformCmdOverride >= 0)
		Log("plugin platform: command-line override=%d saved=%d", g_pluginPlatformCmdOverride, g_optPluginPlatform ? 1 : 0);
	CrashGuardBootstrap();
	g_cacheOffloadLaunch=g_optCacheOffload;
	if(g_cacheOffloadLaunch){
		skeeto_cache::StartWorker(true,bootRoot);
	}
	UiLanguageInit();
	MainUiLayoutReset(); // Generate defaults after ini/launch language initialization.
	{char root[MAX_PATH]{};SkeetoGameRoot(root,sizeof(root));MainUiServicesInit(root);MainUiConfigStartupLoad();}
	g_elimPersistActive.store(g_optElim && g_elimMode == 3, std::memory_order_release);
	ElimPersistLoad();
	DamageKillHudSyncCounterSettings();
	g_skeetoParticlePlatformCmdOverride = CmdLineParticlePlatformOverride();
	if (g_skeetoParticlePlatformCmdOverride >= 0)
		Log("particle platform: command-line override=%d saved=%d",
			g_skeetoParticlePlatformCmdOverride, g_optSkeetoParticlePlatform ? 1 : 0);
	else if (g_skeetoParticlePlatformCmdOverride == -2)
		Log("particle platform: invalid -skeeto_particle_platform value; using saved=%d",
			g_optSkeetoParticlePlatform ? 1 : 0);
	BackgroundApplyConfig();
	if (g_optBackgroundEngine
		&& g_backgroundCoreInitialized.load(std::memory_order_acquire))
		SkeetoBackgroundPreloadLoose();
	Log("==== Skeeto proxy boot (DIY styles) ====");
	if (hOrig)
		Log("native Necola reused/loaded (Steam-compatible coexistence)");
	else if (g_optNecolaAutoload)
		Log("native Necola not present/recognized — Skeeto-only");
	else
		Log("native Necola auto-loading disabled — Skeeto-only");
	SkeetoBootstrapMigrationNoticeOnce();
	CrashInstallFilter();
	Log("gameDir=%s (catalog waits for IFileSystem GAME / LevelInit)", g_gameL4d2Dir);

	DWORD particleChainDeadline = 0;
	for (int i = 0; i < 180; ++i) {
		// Keep the existing early console command attempt for autoexec.
		// Owned variables only resolve their ABI here; they register on Paint.
		if (!g_engine && GetModuleHandleA("engine.dll"))
			g_engine = GetIface("engine.dll", "VEngineClient013");
		if (!g_cvar && GetModuleHandleA("vstdlib.dll"))
			g_cvar = GetIface("vstdlib.dll", "VEngineCvar007");
		if (g_cvar && GetModuleHandleA("client.dll")) {
			RegisterSkeetoCvarCommands();
			PrepareSkeetoOwnedConVarABI();
		}
		// Must be armed before client.dll builds its first particle manifest. The
		// installer is a no-op unless the user enabled this option before launch.
		InstallSkeetoParticleManifestHook();
		if ((g_optBackgroundEngine||g_optMainMenuUi||g_nativeUiWanted.load(std::memory_order_relaxed)||g_mainUiBackgroundOnly.load(std::memory_order_relaxed)) && !g_backgroundEarlyPaintHooked && GetModuleHandleA("engine.dll")
			&& GetModuleHandleA("gameui.dll") && GetModuleHandleA("vguimatsurface.dll")) {
			if (!g_engine)
				g_engine = GetIface("engine.dll", "VEngineClient013");
			InstallBackgroundEarlyPaintHook();
		}
		if (GetModuleHandleA("serverbrowser.dll") && GetModuleHandleA("client.dll") && GetModuleHandleA("engine.dll")) {
			// Necola's supported manifest hook is installed by its own startup worker
			// once serverbrowser is ready. Give that one bounded 1.5s window to
			// appear, then chain it; no game interfaces or filesystem APIs are used
			// while waiting.
			if (SkeetoParticlePlatformEffectiveEnabled() && g_dbgNecolaOrig
				&& !g_skeetoParticleManifestHookInstalled
				&& !g_skeetoParticleManifestInstallRefused) {
				const DWORD now = GetTickCount();
				if (!particleChainDeadline) particleChainDeadline = now + 1500;
				if ((int32_t)(particleChainDeadline - now) > 0) {
					Sleep(25);
					continue;
				}
			}
			break;
		}
		Sleep(500);
	}
	if ((g_optBackgroundEngine||g_optMainMenuUi||g_nativeUiWanted.load(std::memory_order_relaxed)||g_mainUiBackgroundOnly.load(std::memory_order_relaxed)) && !g_backgroundEarlyPaintHooked && GetModuleHandleA("gameui.dll")) {
		if (!g_engine)
			g_engine = GetIface("engine.dll", "VEngineClient013");
		InstallBackgroundEarlyPaintHook();
	}
	Sleep(2500);
	// A final no-op-safe attempt covers late Necola initialization without
	// extending the regular Skeeto bootstrap beyond its existing delay.
	InstallSkeetoParticleManifestHook();

	// A marker left by the startup updater may be opened immediately. Workshop
	// download monitoring itself runs later on this worker, never in Paint.
	SkeetoWorkshopTryOpenChangelog();

	g_engine = GetIface("engine.dll", "VEngineClient013");
	g_events = GetIface("engine.dll", "GAMEEVENTSMANAGER002");
	g_entlist = GetIface("client.dll", "VClientEntityList003");
	g_trace = GetIface("engine.dll", "EngineTraceClient003");
	g_engineSound = GetIface("engine.dll", "IEngineSoundClient003");
	g_cvar = GetIface("vstdlib.dll", "VEngineCvar007");
	Log("engine=%p events=%p entlist=%p trace=%p engSound=%p cvar=%p",
		g_engine, g_events, g_entlist, g_trace, g_engineSound, g_cvar);

	// A missing required interface must not publish ready or install entity consumers.
	// Optional interfaces retain their existing per-feature fallback paths.
	if (!g_engine || !g_entlist) {
		Log("core startup stopped: required engine/entity interface missing");
		SktBootstrapMark(SKT_BOOT_FAILED);
	} else {
		UnlockOverlayCommand();
		XhairEngineUnlockCvars();
		PrepareSkeetoOwnedConVarABI();
		RegisterSkeetoMenuCommand();
		ListenLocalCsEnsure();
		FxHpCsEnsure();
		Log("menu: Win32 overlay (GDI); [ key or: bind <key> skeeto_menu");

		const char* dispPat =
			"55 8B EC 8B 45 08 50 E8 ?? ?? ?? ?? 8B 4D 1C 8B 55 18 51 8B 4D 14 52 8B";
		uintptr_t dispHits[8]{};
		int dispCount = CountPat("client.dll", dispPat, dispHits, 8);
		Log("DispatchParticleEffect pattern hits=%d", dispCount);
		for (int i = 0; i < dispCount && i < 8; ++i)
			Log("  hit[%d]=%p", i, (void*)dispHits[i]);
		// Ambiguous match > refuse (historically hits=1). Wrong first-hit would crash on first FX.
		uintptr_t disp = (dispCount == 1) ? dispHits[0] : 0;
		if (disp && IsExec((void*)disp)) {
			g_dispatch = (DispatchParticleFn)disp;
			Log("DispatchParticleEffect=%p", (void*)disp);
		} else {
			Log("ERROR: DispatchParticleEffect not found (need exactly 1 hit, got %d)", dispCount);
		}

		uintptr_t prec = FindPat("client.dll",
			"55 8B EC 8B 0D ?? ?? ?? ?? 85 C9 75 07 B8");
		if (prec && IsExec((void*)prec)) {
			g_precache = (PrecacheParticleFn)prec;
			Log("PrecacheParticleSystem=%p", (void*)prec);
		} else {
			Log("ERROR: PrecacheParticleSystem not found");
		}

		SkeetoResolveNetvars();
		WeaponCapacityResolve();
		Log("m_fFlags=%d m_vecOrigin=%d m_vecOriginCommon=%d m_iTeamNum=%d m_iHealth=%d m_lifeState=%d m_vecViewOffset=%d m_isIncapacitated=%d m_iObserverMode=%d owner=%d wepOwner=%d wepId=%d modelIdx=%d",
			g_offFlags, g_offOrigin, g_offOriginCommon, g_offTeam, g_offHealth, g_offLifeState, g_offViewOffset,
			g_offIsIncapacitated, g_offObserverMode, g_offOwnerEntity, g_offWeaponOwner, g_offWeaponID, g_offModelIndex);

		g_ready = true;
		SktBootstrapMark(SKT_BOOT_READY);
		SktProbe(bootRoot, "core", "ready");
		GameEventsEnsureListeners();
		EnsureClientLevelHooks();
		Log("ready listening=%d (worker: no engine APIs after Paint owns thread)", g_listening ? 1 : 0);
		skplugins::Start(bootRoot,pluginPlatformAtLaunch); // One-shot, off before filesystem work; core is already ready.

		bool wasInGame = false;
		bool wasConnected = false;
		int tick = 0;
		while (g_run.load(std::memory_order_relaxed)) {
			CrashMark(kBcWorker);
			BackgroundLifecyclePump();
			// Filesystem-only workshop monitor. No engine API / cvar / ClientCmd here.
			SkeetoWorkshopUpdatePump();
			// Edit-keys list file sync (Win32 only; jobs posted by KbListSectionTick).
			KbListSectionWorkerPump();
			ViewModelWorkerPump();
			EscUiWorkerPump(); // One bounded DLL-owned configuration snapshot, no Source calls.
			MainUiServicesWorkerPump(); // bounded Win32/UDP jobs; never Source APIs
			MemoryHudWorkerPump(); // bounded Windows-only address-space scan
			DamageKillHudCounterWorker(false);
			if (g_elimPersistLoadPending.exchange(false, std::memory_order_acq_rel))
				ElimPersistLoad();
			if (g_elimPersistSavePending.exchange(false, std::memory_order_acq_rel))
				ElimPersistSaveWorker();
			// Quitting / module teardown: stop touching engine interfaces (L4N otherwise
			// reports a "crash" dialog on intentional exit).
			if (!GetModuleHandleA("engine.dll") || !GetModuleHandleA("client.dll"))
				break;
			{
				HWND gw = (g_gameHwnd && IsWindow(g_gameHwnd)) ? g_gameHwnd : FindGameWindow();
				if (gw) {
					g_gameHwnd = gw;
					g_sawGameWindow = true;
				} else if (g_sawGameWindow)
					break; // Valve001 gone = Host_Shutdown; GetModuleHandle still succeeds
			}
			if (g_engine && !IfaceAlive(g_engine))
				break;

			// §21/§26 working shape: after Paint owns the game thread, worker must not
			// call Eng*/ListenPump/Sample/XhairTick (ClientCmd/cvar/entity). Keep light
			// Win32 park + session edges on atomics here — do NOT dump that onto Paint.
			const bool paintOwns = g_paintTid != 0;
			bool connected = false;
			bool ingame = false;
			if (paintOwns) {
				connected = g_paintConnected.load(std::memory_order_relaxed);
				ingame = g_paintInGame.load(std::memory_order_relaxed);
			} else {
				connected = g_engine && EngConnected();
				ingame = g_engine && EngInGame();
				TickPurePolicy(connected, ingame);
				ListenPump();
			}

			if (ingame && !wasInGame) {
				if (g_elimPersistActive.load(std::memory_order_acquire))
					ElimPersistSaveWorker();
				IdleSwapHudClearQuiet();
				g_localUserId = -1;
				MenuForceClose();
				HitFeedbackResetStyleStreaks();
				if (!paintOwns)
					RefreshLocalUserId();
				if (paintOwns) {
					// LevelInit normally queued the same reset already. Only provide a
					// fallback when that hook was unavailable/missed; do not refresh the
					// event listener twice on every ordinary chapter.
					const DWORD levelAt = g_levelInitResetRequestedAt.load(std::memory_order_relaxed);
					const DWORD now = GetTickCount();
					if (!levelAt || now - levelAt > 10000u) {
						g_mapEnterGameThreadResetPending.store(true, std::memory_order_release);
						g_mapEnterCvarReapplyPending.store(true, std::memory_order_release);
						g_overlayBoundaryClearPending.store(true, std::memory_order_release);
					}
				}
				else {
					// Before EngineVGui::Paint owns the game thread this is the legacy
					// startup path; there is no concurrent Paint/event-manager mutation.
					HitFeedbackClearOnMapBoundary();
					SiHealthResetCombatCache();
					TeamHudResetSurvivorSetCache();
					TeamHudResetRuntimeState();
					SignalHudReset();
					GameEventsEnsureListeners();
				}
				g_spawnQuietUntil.store(GetTickCount() + 3000, std::memory_order_relaxed);
				g_offSurvCharServer = -1;
				Log("map enter observed: reset=%s styles=%d ci=%s si=%s localUid=%d",
					paintOwns ? "paint-pending/coalesced" : "startup-direct",
					DlcGetCatalog()->count,
					DlcGetSelected("ci")[0] ? DlcGetSelected("ci") : "off",
					DlcGetSelected("si")[0] ? DlcGetSelected("si") : "off",
					g_localUserId);
			}
			if (!ingame && wasInGame) {
				HitFeedbackResetStyleStreaks();
				MenuForceClose();
				XhairHideNow();
			}
			if (!connected && wasConnected) {
				if (!paintOwns) DamageKillHudOnDisconnect();
				DamageKillHudCounterWorker(true);
				if (g_elimPersistActive.load(std::memory_order_acquire)) {
					ElimPersistSaveWorker();
				} else {
					ElimResetCounts();
					g_elimLastMap[0] = 0;
				}
			}
			wasInGame = ingame;
			wasConnected = connected;
			// Win32 park / nudge only (atomics when paintOwns). Paint also MenuTick for draw path.
			MenuTick();
			if (!paintOwns)
				XhairTick();
			if (ingame && SkeetoFeaturesOn()) {
				if (!paintOwns)
					SiHealthSampleMeleeWindow();
				++tick;
				if (!paintOwns && (tick % 40) == 0)
					RefreshLocalUserId();
				if ((tick % 200) == 0) {
					HWND hFg = nullptr, hFocus = nullptr, hCap = nullptr;
					InputFocusSample(&hFg, &hFocus, &hCap);
					char fgc[64]{}, foc[64]{}, capc[64]{};
					HwndClassShort(hFg, fgc, 64);
					HwndClassShort(hFocus, foc, 64);
					HwndClassShort(hCap, capc, 64);
					Log("heartbeat calls=%ld local=%d life=%d team=%d obs=%d incap=%d localUid=%d hitArmed=%d streak=%d ci=%s si=%s v=%s pureOff=%d listen=%d tick=%d menu=%d park=%d fg=%s focus=%s cap=%s",
						(long)g_fireCalls,
						g_dbgLocalEnt.load(std::memory_order_relaxed),
						g_dbgLifeState.load(std::memory_order_relaxed),
						g_dbgLocalTeam.load(std::memory_order_relaxed),
						g_dbgObsMode.load(std::memory_order_relaxed),
						g_dbgIncap.load(std::memory_order_relaxed),
						g_localUserId, g_hitDetectArmed.load() ? 1 : 0,
						HitFeedbackDiagSiStreak(),
						DlcGetSelected("ci")[0] ? DlcGetSelected("ci") : "off",
						DlcGetSelected("si")[0] ? DlcGetSelected("si") : "off",
						SKEETO_VERSION, SkeetoFeaturesOn() ? 0 : 1,
						ListenIsHost() ? 1 : 0, g_optLocalTick,
						g_menuVisible ? 1 : 0, g_menuParked ? 1 : 0,
						fgc, foc, capc);
				}
			} else {
				++tick;
				if (!g_paintTid && (!g_enginePaintHookLogged || !g_levelInitHookLogged))
					EnsureClientLevelHooks();
			}
			Sleep(50);
		}
	}

	// Stop owned desktop/input activity before any IO or foreign-module teardown.
	g_run.store(false, std::memory_order_release);
	g_ready.store(false, std::memory_order_release);
	if (g_clientUiStopEvent) SetEvent(g_clientUiStopEvent);
	HoldSemiRequestStop();
	HoldSemiReleaseOwnedInput();
	XhairShutdown();
	skeeto_cache::StopWorker();
	ViewModelWorkerPump(); // Finish a posted profile snapshot; no game-owned state reads.
	SktCvarFlushPins(true);
	EscUiWorkerPump(); // Finish a posted ESC document; never restore game-owned panels here.
	if (g_elimPersistLoadPending.exchange(false, std::memory_order_acq_rel))
		ElimPersistLoad();
	if (g_elimPersistSavePending.exchange(false, std::memory_order_acq_rel)
		|| g_elimPersistActive.load(std::memory_order_acquire))
		ElimPersistSaveWorker();
	DamageKillHudCounterWorker(true);
	MainUiServicesShutdown();
	SkeetoWorkshopUpdateShutdown();
	// RecvProps, renderer slots and cvar vtables belong to game DLLs, which may
	// already be gone here. Runtime option edges retain their live-thread cleanup.
	// Loading patches restore only at live game-thread option edges. The worker
	// can reach here after engine/filesystem unload; never write those addresses.
	g_ready = false;
	if (g_backgroundCoreInitialized.load(std::memory_order_acquire))
		SkeetoBackgroundSignalStop();
	MenuForceClose();
	MenuDestroyWindow();
	SkeetoSafeMusicShutdown();
	SkeetoLastMusicShutdown();
	if (g_backgroundCoreInitialized.exchange(false, std::memory_order_acq_rel))
		SkeetoBackgroundShutdown();
	Log("worker exit (clean shutdown)");
	LogClose();
	return 0;
}


bool HitFeedbackMenuParticlePlatformEffective() { return SkeetoParticlePlatformEffectiveEnabled(); }
int HitFeedbackMenuParticlePlatformCmdOverride() { return g_skeetoParticlePlatformCmdOverride; }
bool HitFeedbackMenuCatalogRecoveryDone() { return g_feedbackCatalogRecoveryDone; }
void HitFeedbackMenuCycleStreakWindow(int dir) { HitFeedbackCycleStreakWindow(dir); }
void HitFeedbackMenuPrecache(const char* reason) {
	if (g_engine && EngInGame() && !EngDrawingLoading())
		PrecacheSelectedParticles(reason);
}
void HitFeedbackMenuOnKillFxEnabled() {
	if (g_engine && EngInGame() && !EngDrawingLoading())
		PrecacheSelectedParticles("menu-selection");
}
void HitFeedbackMenuOnIconDisabled() {
	if (g_overlayClearAt)
		g_overlayBoundaryClearPending.store(true, std::memory_order_release);
}
void HitFeedbackMenuResetStyleStreaks() { HitFeedbackResetStyleStreaks(); }
void HitFeedbackMenuNoteBottom(int designY) { MenuNoteBottom(designY); }

BOOL APIENTRY ClientRuntimeDllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
	if (reason == DLL_PROCESS_ATTACH) {
		// Reject a second physical copy before any worker or hook is started.
		// The loader unmaps this rejected image instead of retaining a dummy DLL.
		if (!SktBootstrapClaim(hModule)) return FALSE;
		g_self = hModule;
		DisableThreadLibraryCalls(hModule);
		g_run = true;
		if (HANDLE t = CreateThread(nullptr, 0, MainThread, nullptr, 0, nullptr))
			CloseHandle(t);
		else { g_run = false; SktBootstrapAbandon(); }
	} else if (reason == DLL_PROCESS_DETACH) {
		if (!SktBootstrapOwnsRuntime()) return TRUE;
		if (!lpReserved) {
			WeaponCapacityStop(); LaserRoundRestoreProxy(); ThrowNoticeRestoreProxy(); CrashGuardRestoreIndexEntry();
		}
		// Stop worker before CRT/engine teardown. Do not Wait here (DllMain deadlock risk).
		g_run = false;
		g_ready = false;
		if (g_clientUiStopEvent) SetEvent(g_clientUiStopEvent);
		if (g_backgroundCoreInitialized.load(std::memory_order_acquire))
			SkeetoBackgroundSignalStop();
		(void)lpReserved;
	}
	return TRUE;
}

extern "C" __declspec(dllexport) void necola_export() {}
extern "C" __declspec(dllexport) const SktBootstrapIdentity* __cdecl SkeetoBootstrapQuery() {
	return &sktBootstrapIdentity;
}
