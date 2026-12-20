#include "settings/skeeto_listen_local_settings.h"

#include "bus/skeeto_host.h"
#include "clientux/listen/skeeto_listen_local.h"
#include "clientux/listen/skeeto_listen_slots_policy.h"
#include "clientux/listen/skeeto_listen_director.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/helpers/skeeto_surf_helpers.h"

#include <cstdio>
#include <cstring>

bool g_optNecolaAutoload = true;

int g_optLocalTick = 0;
int g_optLocalNb = 0;
bool g_optLocalAllow0Lerp = false;
int g_optLocalLerp = -1;
bool g_optLocalIdleSolo = false;
bool g_optLocalIdleNoDelay = false;
int g_optLocalAa = 10;
bool g_optLocalCharChange = false;
bool g_optLocalBug = false;
bool g_optLocalBugBox = true;
bool g_optLocalDirector = false;
bool g_optLocalNoFall = false;
bool g_optLocalMeleeScriptTiming = false;
bool g_optLocalPausable = false;
bool g_optLocalBlockSmoker = false;
bool g_optLocalExpandedSlots = false;
int g_optLocalSlotCapacity = listen_slots::kDefaultExpandedCapacity;

bool g_localDirectorAbs = false;
int g_localDirectorAlign = 1;
int g_localDirectorOffX = 18;
int g_localDirectorOffY = 72;
int g_localDirectorFont = 18;
int g_localDirectorScale = 100;

bool g_optLocalViewRoll = false;
int g_optLocalViewRollAngle = 4;
int g_optLocalViewRollSpeed = 200;

bool g_optLocalDebugNoise = false;
bool g_optLocalDebugSpawnAreas = false;
bool g_optLocalDebugHitboxes = false;
int g_optLocalDebugFootsteps = 0;
bool g_optLocalDebugInferno = false;
bool g_optLocalDebugChainsaw = false;
bool g_optLocalDebugShowSwings = false;
bool g_optLocalDebugExplosiveRadius = false;
bool g_optLocalDebugTongue = false;
bool g_optLocalDebugTankRock = false;
bool g_optLocalDebugVomit = false;

void ListenLocalSettingsResetDefaults() {
	g_optNecolaAutoload = true;
	g_optLocalTick = 0;
	g_optLocalNb = 0;
	g_optLocalAllow0Lerp = false;
	g_optLocalLerp = -1;
	g_optLocalIdleSolo = false;
	g_optLocalIdleNoDelay = false;
	g_optLocalAa = 10;
	g_optLocalCharChange = false;
	g_optLocalBug = false;
	g_optLocalBugBox = true;
	g_optLocalDirector = false;
	g_optLocalNoFall = false;
	g_optLocalMeleeScriptTiming = false;
	g_optLocalPausable = false;
	g_optLocalBlockSmoker = false;
	g_optLocalExpandedSlots = false;
	g_optLocalSlotCapacity = listen_slots::kDefaultExpandedCapacity;
	ListenLocalSettingsResetHooks();
	g_localDirectorFont = 18;
	g_localDirectorScale = 100;
	LocalDirectorResetPos();
	g_optLocalDebugNoise = false;
	g_optLocalDebugSpawnAreas = false;
	g_optLocalDebugHitboxes = false;
	g_optLocalDebugFootsteps = 0;
	g_optLocalDebugInferno = false;
	g_optLocalDebugChainsaw = false;
	g_optLocalDebugShowSwings = false;
	g_optLocalDebugExplosiveRadius = false;
	g_optLocalDebugTongue = false;
	g_optLocalDebugTankRock = false;
	g_optLocalDebugVomit = false;
	g_optLocalViewRoll = false;
	g_optLocalViewRollAngle = 4;
	g_optLocalViewRollSpeed = 200;
	g_viewRollAdjSel = 0;
}

void ClampLocalViewRollAngle() {
	if (g_optLocalViewRollAngle < 0) g_optLocalViewRollAngle = 0;
	if (g_optLocalViewRollAngle > 12) g_optLocalViewRollAngle = 12;
}

void ClampLocalViewRollSpeed() {
	if (g_optLocalViewRollSpeed < 0) g_optLocalViewRollSpeed = 0;
	if (g_optLocalViewRollSpeed > 500) g_optLocalViewRollSpeed = 500;
}

int ListenCycleTick(int cur) {
	if (cur == 0) return 30;
	if (cur == 30) return 60;
	if (cur == 60) return 100;
	if (cur == 100) return 128;
	return 0;
}

int ListenCycleLerp(int cur) {
	static const int kMs[] = {-1, 0, 24, 40, 60, 100};
	int idx = 0;
	for (int i = 0; i < 6; ++i) {
		if (kMs[i] == cur) { idx = i; break; }
	}
	return kMs[(idx + 1) % 6];
}

int ListenCycleAa(int cur) {
	if (cur == 10) return 100;
	if (cur == 100) return 400;
	if (cur == 400) return 1000;
	return 10;
}

void LocalDirectorResetPos() {
	g_localDirectorAbs = false;
	g_localDirectorAlign = 1;
	g_localDirectorOffX = 18;
	g_localDirectorOffY = 72;
}

void ClampLocalDirectorHud() {
	ClampHud6(&g_localDirectorAlign, &g_localDirectorOffX, &g_localDirectorOffY,
		&g_localDirectorFont, g_localDirectorAbs);
	g_localDirectorScale = HudClampScale(g_localDirectorScale);
}

void ClampListenOpts() {
	if (g_optLocalTick != 0 && g_optLocalTick != 30 && g_optLocalTick != 60
		&& g_optLocalTick != 100 && g_optLocalTick != 128)
		g_optLocalTick = 0;
	if (g_optLocalNb < 0) g_optLocalNb = 0;
	if (g_optLocalNb > 3) g_optLocalNb = 3;
	if (g_optLocalLerp != -1 && g_optLocalLerp != 0 && g_optLocalLerp != 24
		&& g_optLocalLerp != 40 && g_optLocalLerp != 60 && g_optLocalLerp != 100)
		g_optLocalLerp = -1;
	if (g_optLocalAa != 10 && g_optLocalAa != 100 && g_optLocalAa != 400 && g_optLocalAa != 1000)
		g_optLocalAa = 10;
	ClampLocalViewRollAngle();
	ClampLocalViewRollSpeed();
	ClampLocalDirectorHud();
}

static void ListenLocalSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"local_tick=%d\n"
		"local_nb=%d\n"
		"local_allow0lerp=%d\n"
		"local_lerp=%d\n"
		"local_idle_solo=%d\n"
		"local_idle_nodelay=%d\n"
		"local_aa=%d\n"
		"local_char_change=%d\n"
		"local_bug=%d\n"
		"local_bug_box=%d\n"
		"local_director=%d\n"
		"local_nofall=%d\n"
		"local_melee_script_timing=%d\n"
		"local_pausable=%d\n"
		"local_block_smoker=%d\n"
		"local_slots31=%d\n"
		"local_slot_capacity=%d\n"
		"local_director_abs=%d\n"
		"local_director_align=%d\n"
		"local_director_offset_x=%d\n"
		"local_director_offset_y=%d\n"
		"local_director_font=%d\n"
		"local_director_scale=%d\n"
		"local_view_roll=%d\n"
		"local_view_roll_angle=%d\n"
		"local_view_roll_speed=%d\n"
		"necola_autoload=%d\n",
		g_optLocalTick,
		g_optLocalNb,
		g_optLocalAllow0Lerp ? 1 : 0,
		g_optLocalLerp,
		g_optLocalIdleSolo ? 1 : 0,
		g_optLocalIdleNoDelay ? 1 : 0,
		g_optLocalAa,
		g_optLocalCharChange ? 1 : 0,
		g_optLocalBug ? 1 : 0,
		g_optLocalBugBox ? 1 : 0,
		g_optLocalDirector ? 1 : 0,
		g_optLocalNoFall ? 1 : 0,
		g_optLocalMeleeScriptTiming ? 1 : 0,
		g_optLocalPausable ? 1 : 0,
		g_optLocalBlockSmoker ? 1 : 0,
		g_optLocalExpandedSlots ? 1 : 0,
		g_optLocalSlotCapacity,
		g_localDirectorAbs ? 1 : 0,
		g_localDirectorAlign,
		g_localDirectorOffX,
		g_localDirectorOffY,
		g_localDirectorFont,
		g_localDirectorScale,
		g_optLocalViewRoll ? 1 : 0,
		g_optLocalViewRollAngle,
		g_optLocalViewRollSpeed,
		g_optNecolaAutoload ? 1 : 0);
	fprintf(f,
		"local_debug_noise=%d\n"
		"local_debug_spawn_areas=%d\n"
		"local_debug_hitboxes=%d\n"
		"local_debug_footsteps=%d\n"
		"local_debug_inferno=%d\n"
		"local_debug_chainsaw=%d\n"
		"local_debug_show_swings=%d\n"
		"local_debug_explosive_radius=%d\n"
		"local_debug_tongue=%d\n"
		"local_debug_tank_rock=%d\n"
		"local_debug_vomit=%d\n",
		g_optLocalDebugNoise ? 1 : 0,
		g_optLocalDebugSpawnAreas ? 1 : 0,
		g_optLocalDebugHitboxes ? 1 : 0,
		g_optLocalDebugFootsteps,
		g_optLocalDebugInferno ? 1 : 0,
		g_optLocalDebugChainsaw ? 1 : 0,
		g_optLocalDebugShowSwings ? 1 : 0,
		g_optLocalDebugExplosiveRadius ? 1 : 0,
		g_optLocalDebugTongue ? 1 : 0,
		g_optLocalDebugTankRock ? 1 : 0,
		g_optLocalDebugVomit ? 1 : 0);
}

static void ListenLocalSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	if (!_stricmp(key, "local_kill_heal") || !_stricmp(key, "local_ai_dmg")
		|| !_stricmp(key, "local_melee_unlock") || !_stricmp(key, "local_saferoom_melee"))
		return;
	int v = 0;
	if (!_stricmp(key, "necola_autoload") && sscanf(value, "%d", &v) == 1)
		g_optNecolaAutoload = v != 0;
	else if (!_stricmp(key, "local_tick") && sscanf(value, "%d", &v) == 1)
		g_optLocalTick = v;
	else if (!_stricmp(key, "local_nb") && sscanf(value, "%d", &v) == 1)
		g_optLocalNb = v;
	else if (!_stricmp(key, "local_allow0lerp") && sscanf(value, "%d", &v) == 1)
		g_optLocalAllow0Lerp = v != 0;
	else if (!_stricmp(key, "local_lerp") && sscanf(value, "%d", &v) == 1)
		g_optLocalLerp = v;
	else if (!_stricmp(key, "local_idle_solo") && sscanf(value, "%d", &v) == 1)
		g_optLocalIdleSolo = v != 0;
	else if (!_stricmp(key, "local_idle_nodelay") && sscanf(value, "%d", &v) == 1)
		g_optLocalIdleNoDelay = v != 0;
	else if (!_stricmp(key, "local_aa") && sscanf(value, "%d", &v) == 1)
		g_optLocalAa = v;
	else if (!_stricmp(key, "local_char_change") && sscanf(value, "%d", &v) == 1)
		g_optLocalCharChange = v != 0;
	else if (!_stricmp(key, "local_bug") && sscanf(value, "%d", &v) == 1)
		g_optLocalBug = v != 0;
	else if (!_stricmp(key, "local_bug_box") && sscanf(value, "%d", &v) == 1)
		g_optLocalBugBox = v != 0;
	else if (!_stricmp(key, "local_director") && sscanf(value, "%d", &v) == 1)
		g_optLocalDirector = v != 0;
	else if (!_stricmp(key, "local_nofall") && sscanf(value, "%d", &v) == 1)
		g_optLocalNoFall = v != 0;
	else if (!_stricmp(key, "local_melee_script_timing") && sscanf(value, "%d", &v) == 1)
		g_optLocalMeleeScriptTiming = v != 0;
	else if (!_stricmp(key, "local_pausable") && sscanf(value, "%d", &v) == 1)
		g_optLocalPausable = v != 0;
	else if (!_stricmp(key, "local_block_smoker") && sscanf(value, "%d", &v) == 1)
		g_optLocalBlockSmoker = v != 0;
	else if (!_stricmp(key, "local_slots31") && sscanf(value, "%d", &v) == 1)
		g_optLocalExpandedSlots = v != 0;
	else if (!_stricmp(key, "local_slot_capacity") && sscanf(value, "%d", &v) == 1)
		g_optLocalSlotCapacity = listen_slots::NormalizeExpandedCapacity(v);
	else if (!_stricmp(key, "local_director_abs") && sscanf(value, "%d", &v) == 1)
		g_localDirectorAbs = v != 0;
	else if (!_stricmp(key, "local_director_align") && sscanf(value, "%d", &v) == 1)
		g_localDirectorAlign = v;
	else if (!_stricmp(key, "local_director_offset_x") && sscanf(value, "%d", &v) == 1)
		g_localDirectorOffX = v;
	else if (!_stricmp(key, "local_director_offset_y") && sscanf(value, "%d", &v) == 1)
		g_localDirectorOffY = v;
	else if (!_stricmp(key, "local_director_font") && sscanf(value, "%d", &v) == 1)
		g_localDirectorFont = v;
	else if (!_stricmp(key, "local_director_scale") && sscanf(value, "%d", &v) == 1)
		g_localDirectorScale = v;
	else if (!_stricmp(key, "local_debug_noise") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugNoise = v != 0;
	else if (!_stricmp(key, "local_debug_spawn_areas") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugSpawnAreas = v != 0;
	else if (!_stricmp(key, "local_debug_hitboxes") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugHitboxes = v != 0;
	else if (!_stricmp(key, "local_debug_footsteps") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugFootsteps = v < 0 ? 0 : (v > 3 ? 3 : v);
	else if (!_stricmp(key, "local_debug_inferno") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugInferno = v != 0;
	else if (!_stricmp(key, "local_debug_chainsaw") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugChainsaw = v != 0;
	else if (!_stricmp(key, "local_debug_show_swings") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugShowSwings = v != 0;
	else if (!_stricmp(key, "local_debug_explosive_radius") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugExplosiveRadius = v != 0;
	else if (!_stricmp(key, "local_debug_tongue") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugTongue = v != 0;
	else if (!_stricmp(key, "local_debug_tank_rock") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugTankRock = v != 0;
	else if (!_stricmp(key, "local_debug_vomit") && sscanf(value, "%d", &v) == 1)
		g_optLocalDebugVomit = v != 0;
	else if (!_stricmp(key, "local_view_roll") && sscanf(value, "%d", &v) == 1)
		g_optLocalViewRoll = v != 0;
	else if (!_stricmp(key, "client_view_roll") && sscanf(value, "%d", &v) == 1)
		g_optLocalViewRoll = v != 0;
	else if (!_stricmp(key, "local_view_roll_angle") && sscanf(value, "%d", &v) == 1) {
		g_optLocalViewRollAngle = v;
		ClampLocalViewRollAngle();
	} else if (!_stricmp(key, "local_view_roll_speed") && sscanf(value, "%d", &v) == 1) {
		g_optLocalViewRollSpeed = v;
		ClampLocalViewRollSpeed();
	}
}

struct ListenLocalSettingsReg {
	ListenLocalSettingsReg() {
		SkeetoSettingsRegister({ "listen_local", &ListenLocalSettingsSave, &ListenLocalSettingsLoad });
	}
};
static ListenLocalSettingsReg g_listenLocalSettingsReg;