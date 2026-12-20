#include "clientux/system/skeeto_no_corpse.h"
#include "clientux/system/skeeto_idle_flashlight.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_fcvar_bits.h"
#include "shared/skeeto_client_perf_types.h"
#include "shared/skeeto_render_effects.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>

bool DissSiWanted() { return g_optClientCorpseDissolve; }
bool DissCiWanted() { return g_optClientCorpseDissolveCi; }
bool DissAnyWanted() { return DissSiWanted() || DissCiWanted(); }
// Local CI candidates from the Paint gun trace; death matches these identities.
struct DissCiHurt {
	int idx;
	void* ptr;
	float org[3];
	DWORD at;
	bool haveOrg;
};
constexpr int kDissCiHurtMax = 12;
DissCiHurt g_dissCiHurt[kDissCiHurtMax]{};
int g_dissCiHurtN = 0;

// Enemy corpse clear: event-driven only (never scan the whole entlist each paint —
// that dropped 250fps→50). -lv death anims are NOT ragdolls.
// Hard rule: NEVER hide player slots 1–64 (SI/Tank/survivors). Hiding those
// made fast-respawn SI invisible.
// SI: zero special/boss (+ overall) ragdoll cvars; death arms destroy pulses.
// CI/Witch: zero generic (+ overall) maxcount; zombie_death.victim tracks exact
// corpse hide + destroy pulses (no PDU / DME / blind NODRAW scans).
static struct {
	bool have;
	int special;
	int generic;
	int boss;
	bool haveAll;
	int all;
	float lvFade;
} g_ragdollSnap = { false, 8, 8, 8, false, 8, 0.5f };

static constexpr int kNoCorpseTrackMax = 64;
static constexpr int kNoCorpsePlayerSlotMax = 64;
static int g_noCorpseEnt[kNoCorpseTrackMax]{};
static void* g_noCorpsePtr[kNoCorpseTrackMax]{};
static DWORD g_noCorpseUntil[kNoCorpseTrackMax]{};
static bool g_noCorpseIsSi[kNoCorpseTrackMax]{};
static int g_noCorpseN = 0;
static int g_noCorpseRagLeft = 0;
static DWORD g_noCorpseRagNextAt = 0;
static int g_noCorpseDestroyLeft = 0;
static DWORD g_noCorpseDestroyNextAt = 0;
static constexpr int kNoCorpseDestroyPulses = 4;
static constexpr DWORD kNoCorpseDestroyFirstDelayMs = 50;
static constexpr DWORD kNoCorpseDestroyGapMs = 50;

static void ClientUxHideEntHard(void* e, int idx);
void ClientUxTrackCorpse(int ent, DWORD holdMs, bool si);

static bool ClientUxIsPlayerSlot(int idx) {
	return idx >= 1 && idx <= kNoCorpsePlayerSlotMax;
}

bool ClientUxIsPlayerPawnClass(const char* name) {
	if (!name || !name[0]) return false;
	// ViewModel class names embed "TerrorPlayer"; exclude before the substring check.
	if (strstr(name, "ViewModel")) return false;
	if (strstr(name, "TerrorPlayer") || strstr(name, "CSPlayer"))
		return true;
	if (!_stricmp(name, "C_BasePlayer") || !_stricmp(name, "CBasePlayer"))
		return true;
	return false;
}

void ClientUxClearNoCorpseTracks() {
	g_noCorpseN = 0;
	g_noCorpseRagLeft = 0;
	g_noCorpseRagNextAt = 0;
	g_noCorpseDestroyLeft = 0;
	g_noCorpseDestroyNextAt = 0;
	memset(g_noCorpseEnt, 0, sizeof(g_noCorpseEnt));
	memset(g_noCorpsePtr, 0, sizeof(g_noCorpsePtr));
	memset(g_noCorpseUntil, 0, sizeof(g_noCorpseUntil));
	memset(g_noCorpseIsSi, 0, sizeof(g_noCorpseIsSi));
}

// Paint/game thread only. ClientCmd silently drops this even after Unlock.
static void ClientUxFireDestroyRagdolls() {
	UnlockConCommand("cl_destroy_ragdolls", 0, kFCvarClientCmdCanExecute);
	EngClientCmdUnrestricted("cl_destroy_ragdolls");
}

// Event/HandleEvent: arm only. Ragdoll often appears a tick after death.
static void ClientUxArmNoCorpseDestroy() {
	if (g_noCorpseDestroyLeft < kNoCorpseDestroyPulses)
		g_noCorpseDestroyLeft = kNoCorpseDestroyPulses;
	const DWORD due = GetTickCount() + kNoCorpseDestroyFirstDelayMs;
	if (!g_noCorpseDestroyNextAt || (LONG)(due - g_noCorpseDestroyNextAt) < 0)
		g_noCorpseDestroyNextAt = due;
}

void ClientUxNoCorpseDestroyPump() {
	if (g_noCorpseDestroyLeft <= 0) return;
	if (!g_optClientNoCorpseSi && !g_optClientNoCorpseCi) {
		g_noCorpseDestroyLeft = 0;
		g_noCorpseDestroyNextAt = 0;
		return;
	}
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
		|| !g_engine || !EngInGame()) {
		g_noCorpseDestroyLeft = 0;
		g_noCorpseDestroyNextAt = 0;
		return;
	}
	const DWORD now = GetTickCount();
	if (g_noCorpseDestroyNextAt && (LONG)(now - g_noCorpseDestroyNextAt) < 0)
		return;
	--g_noCorpseDestroyLeft;
	g_noCorpseDestroyNextAt = g_noCorpseDestroyLeft > 0
		? (now + kNoCorpseDestroyGapMs) : 0;
	ClientUxFireDestroyRagdolls();
}

static void ClientUxUnlockRagdollCvars() {
	static bool s_done = false;
	if (s_done || !g_cvar) return;
	s_done = true;
	const int clear = kFCvarCheat | kFCvarHidden | kFCvarDevOnly;
	UnlockConCommand("cl_ragdoll_maxcount_special", clear, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_ragdoll_maxcount_generic", clear, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_ragdoll_maxcount_boss", clear, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_ragdoll_maxcount", clear, kFCvarClientCmdCanExecute);
	UnlockConCommand("g_ragdoll_lvfadespeed", clear, kFCvarClientCmdCanExecute);
}

static void ClientUxCvarWriteInt(const char* name, int v) {
	CvarSetInt(name, v);
}

static void ClientUxCvarWriteFloat(const char* name, float v) {
	CvarSetFloatValue(name, v);
}

// Shared global corpse limit ownership begin
static void ClientUxApplyCorpseLimit() {
	const bool wanted = SkeetoFeaturesOn() && (g_optClientNoGroundCorpses || g_optClientNoCorpseSi || g_optClientNoCorpseCi);
	if (!wanted && !g_ragdollSnap.haveAll) return;
	void* var = CvarFind("cl_ragdoll_maxcount");
	if (!var) return;
	if (!wanted) {
		ClientUxCvarWriteInt("cl_ragdoll_maxcount", g_ragdollSnap.all);
		g_ragdollSnap.haveAll = false;
		return;
	}
	if (!g_ragdollSnap.haveAll) {
		int value = 0; float unused = 0.f;
		if (!CvarReadPair(var, &value, &unused)) return;
		g_ragdollSnap.all = value; g_ragdollSnap.haveAll = true;
	}
	UnlockConCommand("cl_ragdoll_maxcount", kFCvarCheat | kFCvarDevOnly | kFCvarHidden, kFCvarClientCmdCanExecute);
	ClientUxCvarWriteInt("cl_ragdoll_maxcount", 0);
}
// Shared global corpse limit ownership end

static void ClientUxRagdollSnapOnce() {
	if (g_ragdollSnap.have) return;
	g_ragdollSnap.special = CvarGetIntRange("cl_ragdoll_maxcount_special", 0, 64, 8);
	g_ragdollSnap.generic = CvarGetIntRange("cl_ragdoll_maxcount_generic", 0, 64, 8);
	g_ragdollSnap.boss = CvarGetIntRange("cl_ragdoll_maxcount_boss", 0, 64, 8);
	g_ragdollSnap.lvFade = 0.5f;
	g_ragdollSnap.have = true;
}

void ClientUxApplyNoCorpseCvars(bool force) {
	(void)force;
	if (!g_run.load(std::memory_order_relaxed) || !g_cvar) return;
	const bool features = SkeetoFeaturesOn();
	const bool si = features && g_optClientNoCorpseSi, ci = features && g_optClientNoCorpseCi;
	ClientUxApplyCorpseLimit();
	if (!si && !ci) {
		if (!g_ragdollSnap.have) return;
		ClientUxUnlockRagdollCvars();
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_special", g_ragdollSnap.special);
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_boss", g_ragdollSnap.boss);
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_generic", g_ragdollSnap.generic);
		ClientUxCvarWriteFloat("g_ragdoll_lvfadespeed", g_ragdollSnap.lvFade);
		g_ragdollSnap.have = false;
		return;
	}
	ClientUxUnlockRagdollCvars();
	ClientUxRagdollSnapOnce();
	if (si) {
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_special", 0);
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_boss", 0);
	} else if (g_ragdollSnap.have) {
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_special", g_ragdollSnap.special);
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_boss", g_ragdollSnap.boss);
	}
	if (ci) {
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_generic", 0);
	} else if (g_ragdollSnap.have) {
		ClientUxCvarWriteInt("cl_ragdoll_maxcount_generic", g_ragdollSnap.generic);
	}
}

// Optional client-side renderer pins.  Values are captured once per cvar and
// restored when the corresponding option is disabled; writes happen only on
// menu toggles and the first non-loading map Paint on the game thread.
static struct {
	bool fogOverride = false; int fogOverrideValue = 0;
	bool fogEnd = false; float fogEndValue = 0.f;
	bool fogEndSkybox = false; int fogEndSkyboxValue = 0;
	bool fogMaxDensity = false; float fogMaxDensityValue = 0.f;
	bool farz = false; float farzValue = 0.f;
	bool meleeSwing = false; int meleeSwingValue = 0;
	bool noiseLevel = false; int noiseLevelValue = 0;
	bool spawnAreas = false; int spawnAreasValue = 0;
	bool footsteps = false; int footstepsValue = 0;
	bool infernoDebug = false; int infernoDebugValue = 0;
	bool chainsawDebug = false; int chainsawDebugValue = 0;
	bool showSwings = false; int showSwingsValue = 0;
	bool explosiveRadius = false; int explosiveRadiusValue = 0;
	bool tongueDebug = false; int tongueDebugValue = 0;
	bool tankRockDebug = false; int tankRockDebugValue = 0;
	bool vomitDebug = false; int vomitDebugValue = 0;
	bool flashlightAttach = false; int flashlightAttachValue = 0;
	bool flashlightConstant = false; float flashlightConstantValue = 0.f;
	bool flashlightFar = false; float flashlightFarValue = 0.f;
	bool flashlightFov = false; float flashlightFovValue = 0.f;
	bool flashlightBrightness = false; float flashlightBrightnessValue = 0.f;
	bool flashlightMuzzle = false; int flashlightMuzzleValue = 0;
	bool muzzleflashLight = false; int muzzleflashLightValue = 0;
	bool shadowRenderDist = false; int shadowRenderDistValue = 0;
	bool verticalPunch = false; float verticalPunchValue = 0.f;
	bool rainDensity = false; float rainDensityValue = 0.f;
	bool snowParticles = false; int snowParticlesValue = 0;
	bool fullbright = false; int fullbrightValue = 0;
	bool firstPersonTracers = false; int firstPersonTracersValue = 0;
	bool gunDebugSpread = false; int gunDebugSpreadValue = 0;
	bool glowBrightness = false; float glowBrightnessValue = 0.f;
	bool glowBlur = false; float glowBlurValue = 0.f;
	bool glowState[kGlowStateCvarCount][3]{};
	float glowStateValue[kGlowStateCvarCount][3]{};
	bool modelDecals = false; int modelDecalsValue = 0;
	bool colorCorrection = false; int colorCorrectionValue = 0;
	bool colorCorrectionEntities = false; int colorCorrectionEntitiesValue = 0;
	bool scorch = false; int scorchValue = 0;
	bool incapRoll = false; float incapRollValue = 0.f;
} g_forceCvarSnap;

static void ClientUxForceWriteInt(const char* name, int value) {
	void* var = CvarFind(name);
	if (!var) return;
	int n = 0;
	float f = 0.f;
	if (CvarReadPair(var, &n, &f) && n == value && fabsf(f - (float)value) < 0.001f)
		return;
	CvarSetInt(name, value);
}

static void ClientUxForceWriteFloat(const char* name, float value) {
	void* var = CvarFind(name);
	if (!var) return;
	int n = 0;
	float f = 0.f;
	if (CvarReadPair(var, &n, &f) && fabsf(f - value) < 0.001f)
		return;
	CvarSetFloatValue(name, value);
}

// SkeetoScript Client Perf Presets: independent snap table (not g_listenSnaps).
// Hard-ban: never write mod_load_anims/mesh/vcollide_async (owned by fast-load).
struct ClientPerfEntry {
	unsigned char group;
	bool asFloat;
	const char* name;
	float target;
};
static constexpr ClientPerfEntry kClientPerfEntries[] = {
	{ kClientPerfParticles, false, "cl_particle_fallback_multiplier", 2.f },
	{ kClientPerfParticles, false, "cl_particle_fallback_base", 2.f },
	{ kClientPerfParticles, false, "cl_particle_batch_mode", 2.f },
	{ kClientPerfParticles, false, "mat_reduceparticles", 1.f },
	{ kClientPerfBones, false, "cl_phys_maxticks", 3.f },
	{ kClientPerfBones, false, "anim_3wayblend", 0.f },
	{ kClientPerfBones, false, "BlendBonesMode", 0.f },
	{ kClientPerfBones, false, "phys_enable_experimental_optimizations", 1.f },
	{ kClientPerfBones, false, "phys_enable_simd_optimizations", 1.f },
	{ kClientPerfBones, false, "cl_use_simd_bones", 1.f },
	{ kClientPerfBones, false, "cl_simdbones", 1.f },
	{ kClientPerfBones, false, "r_jiggle_bones", 0.f },
	{ kClientPerfBones, false, "rope_wind_dist", 0.f },
	{ kClientPerfRender, false, "r_shadow_deferred_simd", 1.f },
	{ kClientPerfRender, false, "fast_fogvolume", 1.f },
	{ kClientPerfRender, false, "mat_framebuffercopyoverlaysize", 0.f },
	{ kClientPerfRender, false, "mat_forcehardwaresync", 0.f },
	{ kClientPerfRender, false, "mat_maxframelatency", 0.f },
	{ kClientPerfRender, false, "r_fastzreject", -1.f },
	{ kClientPerfRender, false, "cl_perf_wizard_enable", 1.f },
	{ kClientPerfRender, false, "in_usekeyboardsampletime", 0.f },
	{ kClientPerfSound, false, "snd_spatialize_roundrobin", 1.f },
	{ kClientPerfSound, false, "snd_async_fullyasync", 1.f },
	{ kClientPerfSound, false, "snd_mix_async", 1.f },
	{ kClientPerfSound, false, "dsp_slow_cpu", 1.f },
	{ kClientPerfListenNet, false, "sv_client_min_interp_ratio", -1.f },
	{ kClientPerfListenNet, true, "cl_interp_npcs", 0.1f },
	{ kClientPerfListenNet, false, "sv_consistency", 0.f },
	{ kClientPerfListenNet, false, "sv_pure", 0.f },
};
static constexpr int kClientPerfEntryCount = (int)_countof(kClientPerfEntries);
struct ClientPerfSnap { bool have; int n; float f; };
static ClientPerfSnap g_clientPerfSnaps[kClientPerfEntryCount]{};

void ClientPerfPump() {
	if (!g_run.load(std::memory_order_relaxed) || !g_cvar) return;
	static DWORD s_nextAt = 0;
	const DWORD now = GetTickCount();
	if (!g_clientPerfDirty && s_nextAt && (LONG)(now - s_nextAt) < 0) return;
	s_nextAt = now + 500;
	g_clientPerfDirty = false;
	const bool features = SkeetoFeaturesOn();
	const bool host = ListenDetectHost();
	for (int i = 0; i < kClientPerfEntryCount; ++i) {
		const ClientPerfEntry& e = kClientPerfEntries[i];
		if (!e.name || !_strnicmp(e.name, "mod_load_", 9)) continue; // hard ban
		ClientPerfSnap& snap = g_clientPerfSnaps[i];
		bool on = features && e.group < kClientPerfGroupCount && g_optClientPerf[e.group];
		if (e.group == kClientPerfListenNet) {
			if (!host) on = false;
			// Local listen "allow 0 lerp" owns sv_client_min_interp_ratio.
			if (!_stricmp(e.name, "sv_client_min_interp_ratio") && g_optLocalAllow0Lerp)
				on = false;
		}
		void* var = CvarFind(e.name);
		if (!on) {
			if (snap.have && var) {
				if (e.asFloat) ClientUxForceWriteFloat(e.name, snap.f);
				else ClientUxForceWriteInt(e.name, snap.n);
			}
			snap.have = false;
			continue;
		}
		if (!var) continue;
		if (!snap.have) {
			int n = 0; float f = 0.f;
			if (!CvarReadPair(var, &n, &f)) continue;
			snap.n = n;
			snap.f = f;
			snap.have = true;
		}
		if (e.asFloat) ClientUxForceWriteFloat(e.name, e.target);
		else ClientUxForceWriteInt(e.name, (int)e.target);
	}
}

static bool ClientUxMeleeSwingWritable() {
	static bool warned = false;
	void* var = CvarFind("melee_show_swing");
	if (!var) {
		if (!warned) {
			warned = true;
			Log("force cvar: melee_show_swing unavailable (not a client cvar on this build)");
		}
		return false;
	}
	const int flags = CvarFlagsOf(var);
	// A replicated/server-owned cvar cannot be changed by a client in a remote
	// session.  The listen host is the server process, so it remains writable.
	if (!ListenDetectHost() && (flags & (kFCvarReplicated | kFCvarGameDll))) {
		if (!warned) {
			warned = true;
			Log("force cvar: melee_show_swing is server-owned; remote client cannot change it");
		}
		return false;
	}
	return true;
}

void ClientUxApplyForceCvars(bool force) {
	(void)force;
	if (!g_run.load(std::memory_order_relaxed) || !g_cvar) return;
	const bool features = SkeetoFeaturesOn();
	if (g_optClientNoGroundCorpses || g_ragdollSnap.haveAll) ClientUxApplyNoCorpseCvars(force);

	auto intPin = [&](const char* name, bool on, bool& have, int& saved, int target) {
		void* var = CvarFind(name);
		if (!on) {
			if (have && var) ClientUxForceWriteInt(name, saved);
			if (have && var) have = false;
			return;
		}
		if (!var) return;
		if (!have) {
			int n = 0; float f = 0.f;
			if (!CvarReadPair(var, &n, &f)) return;
			saved = n;
			have = true;
		}
		ClientUxForceWriteInt(name, target);
	};
	auto floatPin = [&](const char* name, bool on, bool& have, float& saved, float target) {
		void* var = CvarFind(name);
		if (!on) {
			if (have && var) ClientUxForceWriteFloat(name, saved);
			if (have && var) have = false;
			return;
		}
		if (!var) return;
		if (!have) {
			int n = 0; float f = 0.f;
			if (!CvarReadPair(var, &n, &f)) return;
			saved = f;
			have = true;
		}
		ClientUxForceWriteFloat(name, target);
	};
	auto brightnessPin = [&](bool on, bool& have, float& saved, float target) {
		if (!on) {
			if (have) IdleFlashlightBrightWrite(saved);
			have = false;
			return;
		}
		if (!have) {
			if (!IdleFlashlightDeferredBrightness(saved)) {
				void* var = CvarFind("r_flashlightbrightness");
				if (!var || !CvarReadPair(var, nullptr, &saved)) return;
			}
			have = true;
		}
		IdleFlashlightBrightWrite(target);
	};
	auto relativeFloatPin = [&](const char* name, bool on, bool& have, float& saved, int pct) {
		void* var = CvarFind(name);
		if (!on) {
			if (have && var) ClientUxForceWriteFloat(name, saved);
			if (have && var) have = false;
			return;
		}
		if (!var) return;
		if (!have) {
			int n = 0; float f = 0.f;
			if (!CvarReadPair(var, &n, &f) || f != f) return;
			saved = f;
			have = true;
		}
		ClientUxForceWriteFloat(name, saved * (float)pct / 100.f);
	};

	const bool fog = g_optClientForceFog && features;
	intPin("fog_override", fog, g_forceCvarSnap.fogOverride,
		g_forceCvarSnap.fogOverrideValue, 1);
	floatPin("fog_end", fog, g_forceCvarSnap.fogEnd,
		g_forceCvarSnap.fogEndValue, 99999.f);
	intPin("fog_endskybox", fog, g_forceCvarSnap.fogEndSkybox,
		g_forceCvarSnap.fogEndSkyboxValue, 0);
	floatPin("fog_maxdensity", fog, g_forceCvarSnap.fogMaxDensity,
		g_forceCvarSnap.fogMaxDensityValue, 0.f);
	floatPin("r_farz", g_optClientForceFarZ && features,
		g_forceCvarSnap.farz, g_forceCvarSnap.farzValue, 999999.f);
	const bool localDebug = features && ListenDetectHost();
	// melee_show_swing is absent or server-owned on some branches.
	intPin("melee_show_swing", g_optClientForceMeleeSwing && localDebug && ClientUxMeleeSwingWritable(),
		g_forceCvarSnap.meleeSwing, g_forceCvarSnap.meleeSwingValue, 1);
	intPin("z_noise_level_display", g_optLocalDebugNoise && localDebug,
		g_forceCvarSnap.noiseLevel, g_forceCvarSnap.noiseLevelValue, 1);
	intPin("z_debug_spawnable_areas", g_optLocalDebugSpawnAreas && localDebug,
		g_forceCvarSnap.spawnAreas, g_forceCvarSnap.spawnAreasValue, 1);
	intPin("sv_showfootsteps", g_optLocalDebugFootsteps > 0 && localDebug,
		g_forceCvarSnap.footsteps, g_forceCvarSnap.footstepsValue, g_optLocalDebugFootsteps);
	intPin("inferno_debug", g_optLocalDebugInferno && localDebug,
		g_forceCvarSnap.infernoDebug, g_forceCvarSnap.infernoDebugValue, 1);
	intPin("chainsaw_debug", g_optLocalDebugChainsaw && localDebug,
		g_forceCvarSnap.chainsawDebug, g_forceCvarSnap.chainsawDebugValue, 1);
	intPin("z_show_swings", g_optLocalDebugShowSwings && localDebug,
		g_forceCvarSnap.showSwings, g_forceCvarSnap.showSwingsValue, 1);
	intPin("upgrade_show_explosive_ammo_radius", g_optLocalDebugExplosiveRadius && localDebug,
		g_forceCvarSnap.explosiveRadius, g_forceCvarSnap.explosiveRadiusValue, 1);
	intPin("tongue_debug", g_optLocalDebugTongue && localDebug,
		g_forceCvarSnap.tongueDebug, g_forceCvarSnap.tongueDebugValue, 1);
	intPin("z_tank_rock_debug", g_optLocalDebugTankRock && localDebug,
		g_forceCvarSnap.tankRockDebug, g_forceCvarSnap.tankRockDebugValue, 1);
	intPin("z_vomit_debug", g_optLocalDebugVomit && localDebug,
		g_forceCvarSnap.vomitDebug, g_forceCvarSnap.vomitDebugValue, 1);
	const bool wantHitboxes = g_optLocalDebugHitboxes && localDebug;
	if (wantHitboxes && !g_localDebugHitboxesApplied) {
		UnlockConCommand("sv_showhitboxes_cursor", kFCvarCheat | kFCvarDevOnly | kFCvarHidden,
			kFCvarClientCmdCanExecute);
		UnlockConCommand("sv_showhitboxes", kFCvarCheat | kFCvarDevOnly | kFCvarHidden,
			kFCvarClientCmdCanExecute);
		EngClientCmd("sv_showhitboxes_cursor");
		g_localDebugHitboxesApplied = true;
	} else if (!wantHitboxes && g_localDebugHitboxesApplied) {
		EngClientCmd("sv_showhitboxes -1");
		g_localDebugHitboxesApplied = false;
	}
	const bool flashlight = g_optClientForceFlashlight && features;
	floatPin("r_flashlightconstant", flashlight,
		g_forceCvarSnap.flashlightConstant, g_forceCvarSnap.flashlightConstantValue, 1.f);
	intPin("r_flashlight_attach_to_viewmodel", flashlight,
		g_forceCvarSnap.flashlightAttach, g_forceCvarSnap.flashlightAttachValue, 0);
	floatPin("r_flashlightfar", flashlight,
		g_forceCvarSnap.flashlightFar, g_forceCvarSnap.flashlightFarValue, 750.f);
	floatPin("r_flashlightfov", flashlight,
		g_forceCvarSnap.flashlightFov, g_forceCvarSnap.flashlightFovValue, 120.f);
	brightnessPin(flashlight,
		g_forceCvarSnap.flashlightBrightness, g_forceCvarSnap.flashlightBrightnessValue,
		(float)g_clientFlashlightBrightnessQ * 0.25f);
	intPin("r_flashlightmuzzleflash", flashlight,
		g_forceCvarSnap.flashlightMuzzle, g_forceCvarSnap.flashlightMuzzleValue, 0);
	intPin("muzzleflash_light", flashlight,
		g_forceCvarSnap.muzzleflashLight, g_forceCvarSnap.muzzleflashLightValue, 0);
	// Some maps leave dynamic-shadow draw distance far too high with a bright
	// flashlight; pin the client cull distance while the force-flashlight pack is on.
	intPin("cl_max_shadow_renderable_dist", flashlight,
		g_forceCvarSnap.shadowRenderDist, g_forceCvarSnap.shadowRenderDistValue, 1);
	floatPin("z_gun_vertical_punch", flashlight,
		g_forceCvarSnap.verticalPunch, g_forceCvarSnap.verticalPunchValue, 0.f);
	const bool noWeather = g_optClientDisableWeather && features;
	floatPin("r_RainParticleDensity", noWeather,
		g_forceCvarSnap.rainDensity, g_forceCvarSnap.rainDensityValue, 0.f);
	intPin("r_SnowParticles", noWeather,
		g_forceCvarSnap.snowParticles, g_forceCvarSnap.snowParticlesValue, 0);
	intPin("mat_fullbright", g_optClientFullbright && features,
		g_forceCvarSnap.fullbright, g_forceCvarSnap.fullbrightValue, 1);
	intPin("inferno_scorch_decals", g_optScorch && features,
		g_forceCvarSnap.scorch, g_forceCvarSnap.scorchValue, 1);
	floatPin("survivor_incapacitated_roll", g_optIncapRoll && features,
		g_forceCvarSnap.incapRoll, g_forceCvarSnap.incapRollValue, -38.f);
	// Vanilla default is 1 (client.dll ConVar string). A previous pin leaves 0 in
	// the live cvar; the snap is process-local, so "off" must not restore that 0.
	const bool noFirstPersonTracers = g_optClientDisableFirstPersonTracers && features;
	if (noFirstPersonTracers) {
		intPin("r_drawtracers_firstperson", true,
			g_forceCvarSnap.firstPersonTracers, g_forceCvarSnap.firstPersonTracersValue, 0);
	} else if (g_forceCvarSnap.firstPersonTracers) {
		if (g_forceCvarSnap.firstPersonTracersValue == 0)
			g_forceCvarSnap.firstPersonTracersValue = 1;
		intPin("r_drawtracers_firstperson", false,
			g_forceCvarSnap.firstPersonTracers, g_forceCvarSnap.firstPersonTracersValue, 0);
	} else {
		static bool s_tracerOffRestored = false;
		if (!s_tracerOffRestored) {
			void* tracerVar = CvarFind("r_drawtracers_firstperson");
			int tracerN = 0;
			float tracerF = 0.f;
			if (tracerVar && CvarReadPair(tracerVar, &tracerN, &tracerF)) {
				s_tracerOffRestored = true;
				if (tracerN == 0) {
					ClientUxForceWriteInt("r_drawtracers_firstperson", 1);
					Log("tracers: option off, restored r_drawtracers_firstperson 1");
				}
			}
		}
	}
	// Fully isolated while never enabled: do not even resolve the debug CVar or
	// query the local entity. Enter this block only to apply it or restore a
	// value captured by an earlier enabled state.
	if (g_optGunDebugSpread || g_forceCvarSnap.gunDebugSpread) {
		const int debugSpreadPlayer = EngLocal();
		intPin("z_gun_debug_spread",
			g_optGunDebugSpread && features && debugSpreadPlayer > 0,
			g_forceCvarSnap.gunDebugSpread, g_forceCvarSnap.gunDebugSpreadValue,
			debugSpreadPlayer);
	}
	const bool glowOwned = features && !g_worldHudRealism && SurvivorGlowWanted();
	relativeFloatPin("cl_glow_brightness", glowOwned && g_survivorGlowBrightnessPct != 100,
		g_forceCvarSnap.glowBrightness, g_forceCvarSnap.glowBrightnessValue,
		g_survivorGlowBrightnessPct);
	relativeFloatPin("cl_glow_blur_scale", glowOwned && g_survivorGlowBlurPct != 100,
		g_forceCvarSnap.glowBlur, g_forceCvarSnap.glowBlurValue,
		g_survivorGlowBlurPct);
	static const char* kGlowStateCvars[kGlowStateCvarCount][3] = {
		{ "cl_glow_infected_vomit_r", "cl_glow_infected_vomit_g", "cl_glow_infected_vomit_b" },
		{ "cl_glow_item_r", "cl_glow_item_g", "cl_glow_item_b" },
		{ "cl_glow_survivor_vomit_r", "cl_glow_survivor_vomit_g", "cl_glow_survivor_vomit_b" },
		{ "cl_glow_item_far_r", "cl_glow_item_far_g", "cl_glow_item_far_b" },
		{ "cl_glow_survivor_health_crit_r", "cl_glow_survivor_health_crit_g", "cl_glow_survivor_health_crit_b" }
	};
	for (int kind = 0; kind < kGlowStateCvarCount; ++kind) {
		const bool configured = g_glowStateColor[kind] >= 0;
		const bool retained = g_forceCvarSnap.glowState[kind][0]
			|| g_forceCvarSnap.glowState[kind][1] || g_forceCvarSnap.glowState[kind][2];
		// The untouched default path performs no CVar lookup or write. Enter only
		// while applying a selected color or restoring a previously captured value.
		if (!configured && !retained) continue;
		const int color = configured ? g_glowStateColor[kind] : 0;
		const float rgb[3] = {
			(float)(color & 0xFF) / 255.f,
			(float)((color >> 8) & 0xFF) / 255.f,
			(float)((color >> 16) & 0xFF) / 255.f
		};
		for (int channel = 0; channel < 3; ++channel) {
			floatPin(kGlowStateCvars[kind][channel], configured && features,
				g_forceCvarSnap.glowState[kind][channel],
				g_forceCvarSnap.glowStateValue[kind][channel], rgb[channel]);
		}
	}
	intPin("r_drawmodeldecals", g_optClientNoModelDecals && features,
		g_forceCvarSnap.modelDecals, g_forceCvarSnap.modelDecalsValue, 0);
	intPin("mat_colorcorrection", g_optClientDisableColorCorrection && features,
		g_forceCvarSnap.colorCorrection, g_forceCvarSnap.colorCorrectionValue, 0);
	intPin("mat_colcorrection_disableentities",
		g_optClientDisableColorCorrectionEntities && features,
		g_forceCvarSnap.colorCorrectionEntities,
		g_forceCvarSnap.colorCorrectionEntitiesValue, 1);
}

// Pin vanilla director_show_intensity. Chapter change / sv_cheats 0 restores CHEAT
// cvars. Same idea as the spread ring, but only written on menu toggle or the
// first non-loading map Paint. Does not touch the custom 8-player director HUD.
void ClientUxApplyDirectorHud(bool force) {
	(void)force;
	if (!g_run.load(std::memory_order_relaxed) || !g_cvar) return;
	static bool s_pinned = false;
	static bool s_haveSnap = false;
	static float s_snap = 0.f;
	static bool s_missingLogged = false;
	static bool s_onLogged = false;
	const bool on = g_optClientDirectorHud && SkeetoFeaturesOn();
	void* var = CvarFind("director_show_intensity");
	if (!var) {
		if (!s_missingLogged) {
			s_missingLogged = true;
			Log("director hud: director_show_intensity missing");
		}
		return;
	}
	if (!on) {
		if (s_pinned) {
			CvarSetFloatValue("director_show_intensity", s_haveSnap ? s_snap : 0.f);
			s_pinned = false;
			s_haveSnap = false;
			s_onLogged = false;
			Log("director hud: vanilla off (restored %.2f)", s_snap);
		}
		return;
	}
	if (!s_pinned) {
		int n = 0;
		float f = 0.f;
		if (CvarReadPair(var, &n, &f)) {
			s_snap = f;
			s_haveSnap = true;
		}
	}
	int n = 0;
	float f = 0.f;
	if (!CvarReadPair(var, &n, &f) || fabsf(f - 1.f) > 0.001f)
		CvarSetFloatValue("director_show_intensity", 1.f);
	s_pinned = true;
	if (!s_onLogged) {
		s_onLogged = true;
		Log("director hud: vanilla pinned");
	}
}

// Black Mesa View Tilt is consumed by client.dll even though sv_rollangle is
// FCVAR_REPLICATED. Numeric writes use the existing local ConVar poke path; no
// command is sent to a remote server. A 1 Hz readback repairs later replication.
static struct {
	bool applied;
	bool haveRestore;
	float restoreAngle;
	float restoreSpeed;
	DWORD verifyAt;
} g_viewRollState{};

void ClientUxApplyViewRoll(bool force) {
	if (!g_run.load(std::memory_order_relaxed) || !g_cvar) return;
	const bool stableInGame = g_paintInGame.load(std::memory_order_relaxed)
		&& !g_paintLoading.load(std::memory_order_relaxed)
		&& !g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)
		&& !g_hudPostMissionQuiet;
	const bool wanted = stableInGame && g_optLocalViewRoll
		&& g_optLocalViewRollAngle > 0 && SkeetoFeaturesOn();
	if (!wanted && !g_viewRollState.applied)
		return;
	const DWORD now = GetTickCount();
	if (wanted && !force && g_viewRollState.applied
		&& (LONG)(now - g_viewRollState.verifyAt) < 0)
		return;

	void* angleVar = CvarFind("sv_rollangle");
	void* speedVar = CvarFind("sv_rollspeed");
	static bool s_missingLogged = false;
	if (!angleVar || !speedVar) {
		if (!s_missingLogged) {
			s_missingLogged = true;
			Log("view roll: %s missing", !angleVar ? "sv_rollangle" : "sv_rollspeed");
		}
		return;
	}
	s_missingLogged = false;

	float currentAngle = 0.f, currentSpeed = 0.f;
	if (!CvarReadPair(angleVar, nullptr, &currentAngle) || currentAngle != currentAngle) return;
	if (!CvarReadPair(speedVar, nullptr, &currentSpeed) || currentSpeed != currentSpeed) return;

	if (!wanted) {
		if (g_viewRollState.haveRestore) {
			if (fabsf(currentAngle - g_viewRollState.restoreAngle) > 0.001f)
				ClientUxCvarWriteFloat("sv_rollangle", g_viewRollState.restoreAngle);
			if (fabsf(currentSpeed - g_viewRollState.restoreSpeed) > 0.001f)
				ClientUxCvarWriteFloat("sv_rollspeed", g_viewRollState.restoreSpeed);
		}
		Log("view roll: released (restored angle %.2f speed %.2f)",
			g_viewRollState.haveRestore ? g_viewRollState.restoreAngle : currentAngle,
			g_viewRollState.haveRestore ? g_viewRollState.restoreSpeed : currentSpeed);
		g_viewRollState = {};
		return;
	}

	const float wantedAngle = (float)g_optLocalViewRollAngle;
	const float wantedSpeed = (float)g_optLocalViewRollSpeed;
	// Differing values while owned are fresh server replication. Preserve them
	// before reapplying the local visual preference. A forced call while already
	// owned is a menu change, not replication.
	if (!g_viewRollState.haveRestore) {
		g_viewRollState.restoreAngle = currentAngle;
		g_viewRollState.restoreSpeed = currentSpeed;
		g_viewRollState.haveRestore = true;
	} else if (!force) {
		if (fabsf(currentAngle - wantedAngle) > 0.001f)
			g_viewRollState.restoreAngle = currentAngle;
		if (fabsf(currentSpeed - wantedSpeed) > 0.001f)
			g_viewRollState.restoreSpeed = currentSpeed;
	}
	if (fabsf(currentAngle - wantedAngle) > 0.001f)
		ClientUxCvarWriteFloat("sv_rollangle", wantedAngle);
	if (fabsf(currentSpeed - wantedSpeed) > 0.001f)
		ClientUxCvarWriteFloat("sv_rollspeed", wantedSpeed);
	g_viewRollState.applied = true;
	g_viewRollState.verifyAt = now + 1000u;
}

void ClientUxViewRollPump() {
	if (!g_optLocalViewRoll && !g_viewRollState.applied)
		return;
	ClientUxApplyViewRoll(false);
}

static void ClientUxHideEntHard(void* e, int idx) {
	if (!EntReadable(e)) return;
	// Never hide survivor/SI/Tank pawn slots. That is what made respawned SI invisible.
	if (ClientUxIsPlayerSlot(idx)) return;
	const char* cn = EntNetClassName(idx);
	if (ClientUxIsPlayerPawnClass(cn)) return;
	// Draw flags only — do not move origin (that fought prediction and could not be undone).
	if (g_offEffects >= 0 && g_offEffects <= 0x4000) {
		int* pe = (int*)((uint8_t*)e + g_offEffects);
		if (PtrCommitted(pe)) *pe |= kEfNoDraw;
	}
	if (g_offRenderMode >= 0 && g_offRenderMode <= 0x4000) {
		uint8_t* pm = (uint8_t*)e + g_offRenderMode;
		if (PtrCommitted(pm)) *pm = (uint8_t)kRenderNone;
	}
	if (g_offClrRender >= 0 && g_offClrRender <= 0x4000) {
		uint32_t* pc = (uint32_t*)((uint8_t*)e + g_offClrRender);
		if (PtrCommitted(pc)) *pc = 0;
	}
}

static void ClientUxUnhideEnt(void* e) {
	if (!EntReadable(e)) return;
	if (g_offEffects >= 0 && g_offEffects <= 0x4000) {
		int* pe = (int*)((uint8_t*)e + g_offEffects);
		if (PtrCommitted(pe)) *pe &= ~kEfNoDraw;
	}
	if (g_offRenderMode >= 0 && g_offRenderMode <= 0x4000) {
		uint8_t* pm = (uint8_t*)e + g_offRenderMode;
		if (PtrCommitted(pm)) *pm = 0;
	}
	if (g_offClrRender >= 0 && g_offClrRender <= 0x4000) {
		uint32_t* pc = (uint32_t*)((uint8_t*)e + g_offClrRender);
		if (PtrCommitted(pc)) *pc = 0xFFFFFFFFu;
	}
}

static void ClientUxUnhideIdx(int idx) {
	if (idx <= 0 || ClientUxIsPlayerSlot(idx)) return;
	if (ClientUxIsPlayerPawnClass(EntNetClassName(idx))) return;
	void* e = EntGet(idx);
	if (e) ClientUxUnhideEnt(e);
}

static bool ClientUxIsClientRagdollClass(const char* name) {
	if (!name || !name[0]) return false;
	if (!_stricmp(name, "C_ClientRagdoll") || !_stricmp(name, "C_ClientRagdoll2"))
		return true;
	if (!_stricmp(name, "client_ragdoll") || !_stricmp(name, "client_ragdoll2"))
		return true;
	if (!_stricmp(name, "C_InfectedRagdoll") || !_stricmp(name, "CInfectedRagdoll"))
		return true;
	if (!_stricmp(name, "CCSRagdoll") || !_stricmp(name, "C_CSRagdoll"))
		return true;
	if (strstr(name, "Ragdoll") || strstr(name, "ragdoll"))
		return true;
	return false;
}

static bool ClientUxIsInfectedRagdollClass(const char* name) {
	return name && (!_stricmp(name, "C_InfectedRagdoll") || !_stricmp(name, "CInfectedRagdoll"));
}

static bool ClientUxStillCorpse(int idx, void* expect, bool si) {
	void* e = EntGet(idx);
	if (!e || e != expect || !EntReadable(e)) return false;
	if (ClientUxIsPlayerSlot(idx)) return false;
	const char* cn = EntNetClassName(idx);
	if (ClientUxIsPlayerPawnClass(cn)) return false;
	if (ClientUxIsClientRagdollClass(cn))
		return !(si && ClientUxIsInfectedRagdollClass(cn));
	if (si)
		return false;
	// zombie_death already nailed this id. Client m_iHealth / m_lifeState on Infected
	// often lag "alive"; do not use them. Keep hiding while the slot is still that
	// common/Witch; drop only on pointer recycle / class change.
	if (IsCommonInfectedClass(cn))
		return true;
	return false;
}

static void ClientUxArmRagdollPulse() {
	g_noCorpseRagLeft = 3;
	g_noCorpseRagNextAt = GetTickCount();
}

void ClientUxReleaseNoCorpseTracks() {
	for (int i = 0; i < g_noCorpseN; ++i)
		ClientUxUnhideIdx(g_noCorpseEnt[i]);
	ClientUxClearNoCorpseTracks();
}

void ClientUxDropNoCorpseKind(bool si) {
	const bool keepRag = si ? g_optClientNoCorpseCi : g_optClientNoCorpseSi;
	int w = 0;
	for (int i = 0; i < g_noCorpseN; ++i) {
		if (g_noCorpseIsSi[i] == si) {
			const char* cn = EntNetClassName(g_noCorpseEnt[i]);
			if (keepRag && ClientUxIsClientRagdollClass(cn)) {
				g_noCorpseEnt[w] = g_noCorpseEnt[i];
				g_noCorpsePtr[w] = g_noCorpsePtr[i];
				g_noCorpseUntil[w] = g_noCorpseUntil[i];
				g_noCorpseIsSi[w] = !si;
				++w;
				continue;
			}
			ClientUxUnhideIdx(g_noCorpseEnt[i]);
			continue;
		}
		g_noCorpseEnt[w] = g_noCorpseEnt[i];
		g_noCorpsePtr[w] = g_noCorpsePtr[i];
		g_noCorpseUntil[w] = g_noCorpseUntil[i];
		g_noCorpseIsSi[w] = g_noCorpseIsSi[i];
		++w;
	}
	g_noCorpseN = w;
}

void ClientUxTrackCorpse(int ent, DWORD holdMs, bool si) {
	if (ent <= 0) return;
	if (ClientUxIsPlayerSlot(ent)) {
		ClientUxArmRagdollPulse();
		return;
	}
	const char* cn = EntNetClassName(ent);
	if (ClientUxIsPlayerPawnClass(cn)) {
		ClientUxArmRagdollPulse();
		return;
	}
	if (si && ClientUxIsInfectedRagdollClass(cn)) return;
	// Dissolve and no-corpse share this list. CI/Witch entries come from zombie_death.victim.
	const bool diss = si ? DissSiWanted() : DissCiWanted();
	if (si && !g_optClientNoCorpseSi && !diss) return;
	if (!si && !g_optClientNoCorpseCi && !diss) return;
	void* e = EntGet(ent);
	if (!EntReadable(e)) return;
	const DWORD until = GetTickCount() + holdMs;
	for (int i = 0; i < g_noCorpseN; ++i) {
		if (g_noCorpseEnt[i] == ent) {
			if (until > g_noCorpseUntil[i])
				g_noCorpseUntil[i] = until;
			g_noCorpseIsSi[i] = si;
			g_noCorpsePtr[i] = e;
			ClientUxHideEntHard(e, ent);
			return;
		}
	}
	if (g_noCorpseN >= kNoCorpseTrackMax) {
		ClientUxUnhideIdx(g_noCorpseEnt[0]);
		memmove(g_noCorpseEnt, g_noCorpseEnt + 1, (kNoCorpseTrackMax - 1) * sizeof(int));
		memmove(g_noCorpsePtr, g_noCorpsePtr + 1, (kNoCorpseTrackMax - 1) * sizeof(void*));
		memmove(g_noCorpseUntil, g_noCorpseUntil + 1, (kNoCorpseTrackMax - 1) * sizeof(DWORD));
		memmove(g_noCorpseIsSi, g_noCorpseIsSi + 1, (kNoCorpseTrackMax - 1) * sizeof(bool));
		g_noCorpseN = kNoCorpseTrackMax - 1;
	}
	g_noCorpseEnt[g_noCorpseN] = ent;
	g_noCorpsePtr[g_noCorpseN] = e;
	g_noCorpseUntil[g_noCorpseN] = until;
	g_noCorpseIsSi[g_noCorpseN] = si;
	++g_noCorpseN;
	ClientUxHideEntHard(e, ent);
	ClientUxArmRagdollPulse();
}

// Client-only C_EntityDissolve. Game thread only. Paint calls the pump before the
// in-game panel early-out so a closed switch or a map edge can still release
// effects. Not a HUD: do not hang this on HudAnyCustomPaintWanted.
// Backend addresses come from the loaded client.dll. A signature miss leaves
// the menu switch on and spawns nothing.
static constexpr int kDissActiveMax = 6;
static constexpr int kDissPendingMax = 16;
static constexpr int kDissBytes = 0x680;
static constexpr int kDissStart = 0x63C;
static constexpr int kDissFadeInStart = 0x640;
static constexpr int kDissFadeInLen = 0x644;
static constexpr int kDissFadeModelStart = 0x648;
static constexpr int kDissFadeModelLen = 0x64C;
static constexpr int kDissFadeOutStart = 0x650;
static constexpr int kDissFadeOutLen = 0x654;
static constexpr int kDissType = 0x658;
static constexpr int kDissNextSpark = 0x65C;

struct DissActive {
	int fxIndex;
	void* fx;
	int targetIndex;
	void* target;
	int playerUserId;
	unsigned int playerSpawnEpoch;
	uint8_t oldMode;
	uint32_t oldClr;
	int oldEffects;
	bool haveRender;
	bool commonTarget; // CI/Infected class — concurrent budget + never NODRAW
	DWORD expireAt;
};
struct DissPending {
	int kind;
	int id;
	int playerUserId;
	unsigned int playerSpawnEpoch;
	int tries;
	DWORD nextAt;
	DWORD bornAt;
	float origin[3];
	bool haveOrigin;
	bool heavy; // retained for enqueue defer hints (Witch); type is never forced from this
	void* expect; // SI/CI pointer guard; SI also carries userid + player_spawn epoch
};
struct DissRecent {
	int idx;
	void* ptr;
	DWORD at;
};
static DissActive g_dissActive[kDissActiveMax]{};
static int g_dissActiveN = 0;
static DissPending g_dissPending[kDissPendingMax]{};
static int g_dissPendingN = 0;
static constexpr int kDissPlayerLifeMax = 64;
struct DissPlayerLife {
	int userid;
	unsigned int spawnEpoch;
	DWORD touchedAt;
};
static DissPlayerLife g_dissPlayerLife[kDissPlayerLifeMax]{};
static DissRecent g_dissRecent[16]{};
static int g_dissRecentN = 0;

static DissPlayerLife* DissPlayerLifeFind(int userid, bool create) {
	if (userid <= 0) return nullptr;
	const DWORD now = GetTickCount();
	int empty = -1;
	int oldest = -1;
	DWORD oldestAge = 0;
	for (int i = 0; i < kDissPlayerLifeMax; ++i) {
		DissPlayerLife& life = g_dissPlayerLife[i];
		if (life.userid == userid) {
			life.touchedAt = now;
			return &life;
		}
		if (life.userid == 0) {
			if (empty < 0) empty = i;
			continue;
		}
		const DWORD age = now - life.touchedAt;
		if (oldest < 0 || age > oldestAge) {
			oldest = i;
			oldestAge = age;
		}
	}
	if (!create) return nullptr;
	const int slot = empty >= 0 ? empty : oldest;
	if (slot < 0) return nullptr;
	DissPlayerLife& life = g_dissPlayerLife[slot];
	life = {};
	life.userid = userid;
	life.touchedAt = now;
	return &life;
}

static unsigned int DissPlayerLifeEpoch(int userid, bool create) {
	DissPlayerLife* life = DissPlayerLifeFind(userid, create);
	return life ? life->spawnEpoch : 0xFFFFFFFFu;
}

static bool DissPlayerLifeCurrent(int userid, unsigned int spawnEpoch) {
	return userid > 0 && DissPlayerLifeEpoch(userid, false) == spawnEpoch;
}

static void DissPlayerLifeAdvance(int userid) {
	DissPlayerLife* life = DissPlayerLifeFind(userid, true);
	if (!life) return;
	++life->spawnEpoch;
	if (life->spawnEpoch == 0) ++life->spawnEpoch;
}

static bool DissPlayerLifeTracked(int userid) {
	for (int i = 0; i < g_dissPendingN; ++i)
		if (g_dissPending[i].kind == 1 && g_dissPending[i].playerUserId == userid) return true;
	for (int i = 0; i < g_dissActiveN; ++i)
		if (g_dissActive[i].playerUserId == userid) return true;
	return false;
}
static int g_dissBackend = 0;
static int g_dissLogLeft = 6;
static void* (__cdecl* g_dissAlloc)(int) = nullptr;
static void* (__thiscall* g_dissCtor)(void*) = nullptr;
static void (__thiscall* g_dissSetModel)(void*, const void*) = nullptr;
static void (__thiscall* g_dissSetParent)(void*, void*, int) = nullptr;
static void (__thiscall* g_dissSetOrigin)(void*, const float*) = nullptr;
static void (__thiscall* g_dissDelete)(void*, void*) = nullptr;
static void** g_dissDeleteMgr = nullptr;
static void** g_dissVt = nullptr;
static void** g_dissInfectedRagdollVt = nullptr;
static void** g_dissRagdollVt[4]{};
static int g_dissRagdollVtN = 0;
static void (__thiscall* g_dissAddFlags)(void*, int) = nullptr;
static void (__thiscall* g_dissSetEffect)(void*, void*) = nullptr;
static void (__thiscall* g_dissAddLeaf)(void*, int) = nullptr;
static void (__thiscall* g_dissThink)(void*) = nullptr;
static void* g_dissModelInfo = nullptr;
static const void* (__thiscall* g_dissFindModel)(void*, const char*) = nullptr;
static const void* g_dissGlow = nullptr;
static bool g_dissGlowTried = false;
static DWORD g_dissWindowAt = 0;
static int g_dissWindowN = 0;
static DWORD g_dissTick = 0;
static int g_dissTickN = 0;
static DWORD g_dissCiLastApplyAt = 0;
static constexpr DWORD kDissCiMinGapMs = 175; // multi-kill hitch: hard gap between CI creates
static constexpr int kDissCiActiveMax = 3;    // CI share of kDissActiveMax
static constexpr DWORD kDissSiPendingLifeMs = 700;
// Deferred hide of -lv client ragdoll that spawns a tick after dissolve apply.
static float g_dissPulseOrg[3]{};
static DWORD g_dissPulseNextAt = 0;
static DWORD g_dissPulseUntil = 0;
static int g_dissPulseLeft = 0;

static void DissLog(const char* msg) {
	if (g_dissLogLeft <= 0) return;
	--g_dissLogLeft;
	Log("dissolve: %s", msg);
}

static bool DissBytes(const void* p, const void* sig, int n) {
	if (n <= 0 || !PtrCommitted(p) || !PtrCommitted((const uint8_t*)p + n - 1)) return false;
	return memcmp(p, sig, (size_t)n) == 0;
}

static uintptr_t DissRelCall(uintptr_t insn) {
	if (!PtrCommitted((void*)insn) || *(uint8_t*)insn != 0xE8) return 0;
	const int32_t rel = *(int32_t*)(insn + 1);
	const uintptr_t dest = insn + 5 + (uintptr_t)rel;
	return IsExec((void*)dest) ? dest : 0;
}

static void** DissRttiVtable(HMODULE mod, const char* rttiName) {
	// Disabled: a previous page-walk called VirtualQuery per byte across client.dll
	// and froze the game on the first SI death before backend-ready could log.
	(void)mod;
	(void)rttiName;
	return nullptr;
}

static bool ClientUxDissolveResolve() {
	if (g_dissBackend != 0) return g_dissBackend > 0;
	g_dissBackend = -1;
	HMODULE client = GetModuleHandleA("client.dll");
	if (!client) {
		DissLog("client.dll missing");
		return false;
	}
	uintptr_t hits[4]{};
	const int nHits = CountPat("client.dll", "55 8B EC 56 68 80 06 00 00 E8", hits, 4);
	if (nHits <= 0) {
		DissLog("DissolveEffect prologue not found");
		return false;
	}
	const uint8_t* fn = nullptr;
	const uint8_t kPushSize[] = { 0x68, 0x80, 0x06, 0x00, 0x00 };
	const uint8_t kInitSlot[] = { 0x8B, 0x90, 0x70, 0x01, 0x00, 0x00 };
	const uint8_t kParent[] = { 0x6A, 0x00, 0x57, 0x8B, 0xCE, 0xE8 };
	const uint8_t kOrigin[] = { 0x50, 0x8B, 0xCE, 0xE8 };
	const uint8_t kOnData[] = { 0x8B, 0x46, 0x08, 0x8B, 0x50, 0x10, 0x8D, 0x4E, 0x08, 0x6A, 0x00, 0xFF, 0xD2 };
	const uint8_t kStart[] = { 0xF3, 0x0F, 0x11, 0x86, 0x3C, 0x06, 0x00, 0x00 };
	for (int i = 0; i < nHits && i < 4; ++i) {
		const uint8_t* cand = (const uint8_t*)hits[i];
		if (!DissBytes(cand + 4, kPushSize, 5) || *(cand + 9) != 0xE8 || *(cand + 0x17) != 0xE8
			|| !DissBytes(cand + 0x24, kInitSlot, 6) || !DissBytes(cand + 0x39, "\x8B\x0D", 2)
			|| *(cand + 0x3F) != 0x56 || *(cand + 0x40) != 0xE8
			|| !DissBytes(cand + 0x5A, kParent, 6) || !DissBytes(cand + 0x7A, kOrigin, 4)
			|| !DissBytes(cand + 0x64, kOnData, 13) || !DissBytes(cand + 0x87, kStart, 8)
			|| *(cand + 0x4E) != 0x68 || *(cand + 0x55) != 0xE8 || *(cand + 0xFE) != 0xE8)
			continue;
		fn = cand;
		break;
	}
	if (!fn) {
		DissLog("DissolveEffect body does not match this build");
		return false;
	}
	const uintptr_t alloc = DissRelCall((uintptr_t)fn + 9);
	const uintptr_t ctor = DissRelCall((uintptr_t)fn + 0x17);
	const uintptr_t setParent = DissRelCall((uintptr_t)fn + 0x5F);
	const uintptr_t setOrigin = DissRelCall((uintptr_t)fn + 0x7D);
	const uintptr_t del = DissRelCall((uintptr_t)fn + 0x40);
	const uintptr_t addFlags = DissRelCall((uintptr_t)fn + 0x55);
	const uintptr_t setEffect = DissRelCall((uintptr_t)fn + 0xFE);
	void** mgr = *(void***)(fn + 0x3B);
	if (!alloc || !ctor || !setParent || !setOrigin || !del || !addFlags || !setEffect
		|| !mgr || !PtrCommitted(mgr)) {
		DissLog("DissolveEffect call targets failed");
		return false;
	}
	void** vt = nullptr;
	const uint8_t* c = (const uint8_t*)ctor;
	for (int i = 0; i < 0x40; ++i) {
		if (!PtrCommitted(c + i + 6)) break;
		if (c[i] == 0xC7 && c[i + 1] == 0x06) {
			vt = *(void***)(c + i + 2);
			break;
		}
	}
	if (!vt || !PtrCommitted(vt) || !IsExec(vt[0]) || !IsExec(vt[0x170 / 4])) {
		DissLog("C_EntityDissolve vtable failed");
		return false;
	}
	uintptr_t modelHits[2]{};
	if (CountPat("client.dll", "55 8B EC 56 57 8B 7D 08 8B F1 3B 7E 60 74 41", modelHits, 2) != 1) {
		DissLog("SetModelPointer is not unique");
		return false;
	}
	void* mi = GetIface("engine.dll", "VModelInfoClient004");
	if (!mi) mi = GetIface("engine.dll", "VModelInfoClient006");
	if (!IfaceAlive(mi)) {
		DissLog("VModelInfo missing");
		return false;
	}
	auto findModel = (const void* (__thiscall*)(void*, const char*))VGet(mi, 41);
	if (!IsExec((void*)findModel)) {
		DissLog("FindOrLoadModel slot failed");
		return false;
	}
	g_dissAlloc = (void* (__cdecl*)(int))alloc;
	g_dissCtor = (void* (__thiscall*)(void*))ctor;
	g_dissSetParent = (void (__thiscall*)(void*, void*, int))setParent;
	g_dissSetOrigin = (void (__thiscall*)(void*, const float*))setOrigin;
	g_dissDelete = (void (__thiscall*)(void*, void*))del;
	g_dissDeleteMgr = mgr;
	g_dissVt = vt;
	g_dissSetModel = (void (__thiscall*)(void*, const void*))modelHits[0];
	g_dissModelInfo = mi;
	g_dissFindModel = findModel;
	void** thinkVt = nullptr;
	for (int i = 0; i < 0x60; ++i) {
		if (!PtrCommitted(c + i + 7)) break;
		if (c[i] == 0xC7 && c[i + 1] == 0x46 && c[i + 2] == 0x0C) {
			thinkVt = *(void***)(c + i + 3);
			break;
		}
	}
	void* think = (thinkVt && PtrCommitted(thinkVt)) ? thinkVt[1] : nullptr;
	g_dissAddFlags = (void (__thiscall*)(void*, int))addFlags;
	g_dissSetEffect = (void (__thiscall*)(void*, void*))setEffect;
	g_dissAddLeaf = nullptr;
	g_dissThink = IsExec(think) ? (void (__thiscall*)(void*))think : nullptr;
	g_dissInfectedRagdollVt = nullptr;
	g_dissRagdollVtN = 0;
	g_dissLogLeft = 24;
	g_dissBackend = 1;
	Log("dissolve: backend ready think=%d", g_dissThink ? 1 : 0);
	return true;
}

bool ClientUxDissolveBackendFailed() {
	return g_dissBackend < 0;
}

static bool DissIsFx(void* fx) {
	if (!fx || !g_dissVt || !EntReadable(fx)) return false;
	void** vt = *(void***)fx;
	return vt == g_dissVt;
}

static void DissDeleteFx(void* fx) {
	if (!DissIsFx(fx) || !g_dissDelete || !g_dissDeleteMgr || !PtrCommitted(g_dissDeleteMgr)) return;
	void* mgr = *g_dissDeleteMgr;
	if (!mgr || !EntReadable(mgr)) return;
	g_dissDelete(mgr, fx);
}

static void DissDrawFx(void* fx) {
	if (!DissIsFx(fx)) return;
	void* rend = (uint8_t*)fx + 4;
	if (!EntReadable(rend)) return;
	void** rvt = *(void***)rend;
	if (!PtrCommitted(rvt) || !IsExec(rvt[9])) return;
	auto drawModel = (int (__thiscall*)(void*, int, void*))rvt[9];
	uint8_t inst[16]{};
	inst[0] = 255;
	drawModel(rend, 1, inst);
}

static bool DissReadOrigin(void* e, float out[3]) {
	if (!e || !out || g_offOrigin < 0 || g_offOrigin > 0x2000) return false;
	float* o = (float*)((uint8_t*)e + g_offOrigin);
	if (!PtrCommitted(o) || !PtrCommitted(o + 2)) return false;
	out[0] = o[0];
	out[1] = o[1];
	out[2] = o[2];
	return out[0] == out[0] && out[1] == out[1] && out[2] == out[2];
}

static int DissTeam(void* e) {
	if (!e || g_offTeam < 0 || g_offTeam > 0x4000) return -1;
	int* t = (int*)((uint8_t*)e + g_offTeam);
	return PtrCommitted(t) ? *t : -1;
}

static bool DissLooksAlive(void* e, bool common) {
	const int offLife = common ? g_offLifeStateCommon : g_offLifeState;
	const int offHp = common ? g_offHealthCommon : g_offHealth;
	if (offLife < 0 || offLife > 0x4000 || offHp < 0 || offHp > 0x4000) return false;
	uint8_t* life = (uint8_t*)e + offLife;
	int* hp = (int*)((uint8_t*)e + offHp);
	if (!PtrCommitted(life) || !PtrCommitted(hp)) return false;
	return *life == 0 && *hp > 0;
}

static void DissRemember(int idx, void* ptr) {
	if (!ptr) return;
	const DWORD now = GetTickCount();
	for (int i = 0; i < g_dissRecentN; ++i) {
		if (g_dissRecent[i].ptr == ptr) {
			g_dissRecent[i].idx = idx;
			g_dissRecent[i].at = now;
			return;
		}
	}
	if (g_dissRecentN >= 16) {
		memmove(g_dissRecent, g_dissRecent + 1, 15 * sizeof(DissRecent));
		g_dissRecentN = 15;
	}
	g_dissRecent[g_dissRecentN].idx = idx;
	g_dissRecent[g_dissRecentN].ptr = ptr;
	g_dissRecent[g_dissRecentN].at = now;
	++g_dissRecentN;
}

static bool DissRecentHit(void* ptr) {
	const DWORD now = GetTickCount();
	int w = 0;
	bool hit = false;
	for (int i = 0; i < g_dissRecentN; ++i) {
		if ((LONG)(now - g_dissRecent[i].at) > 2000) continue;
		if (g_dissRecent[i].ptr == ptr) hit = true;
		g_dissRecent[w++] = g_dissRecent[i];
	}
	g_dissRecentN = w;
	return hit;
}

static bool DissTargetBusy(void* ptr) {
	for (int i = 0; i < g_dissActiveN; ++i)
		if (g_dissActive[i].target == ptr) return true;
	return DissRecentHit(ptr);
}

static const void* DissGlowModel() {
	if (g_dissGlowTried) return g_dissGlow;
	g_dissGlowTried = true;
	if (!g_dissFindModel || !g_dissModelInfo) return nullptr;
	// Prefer retail L4D2 sprites that exist in pak01 (not HL2-only blueglow1).
	static const char* kPaths[] = {
		"sprites/glow01.vmt",
		"sprites/light_glow01.vmt",
		"sprites/glow.vmt",
		"sprites/laserbeam.vmt",
	};
	for (int i = 0; i < 4; ++i) {
		const void* model = g_dissFindModel(g_dissModelInfo, kPaths[i]);
		if (model) {
			g_dissGlow = model;
			Log("dissolve: glow model=%s", kPaths[i]);
			break;
		}
	}
	if (!g_dissGlow) DissLog("glow sprite model missing");
	return g_dissGlow;
}

static int DissFindIndex(void* fx) {
	if (!fx || !g_entlist) return 0;
	int hi = EntHighestIndex();
	if (hi > 2048) hi = 2048;
	int lo = hi > 96 ? hi - 96 : 1;
	if (lo < 1) lo = 1;
	for (int i = hi; i >= lo; --i) {
		if (EntGet(i) == fx) return i;
	}
	return 0;
}

static void DissWriteFloat(void* fx, int off, float v) {
	float* p = (float*)((uint8_t*)fx + off);
	if (PtrCommitted(p)) *p = v;
}

static void DissHideTarget(const DissActive* slot);
static void DissHideNearOrigin(const float* origin, void* except);
static void DissArmRagPulse(const float* origin);
static void DissPumpRagPulse(DWORD now);

static bool DissApply(void* target, int targetIndex, bool trustExactId,
	int playerUserId = 0, unsigned int playerSpawnEpoch = 0) {
	if (!ClientUxDissolveResolve() || !target || !EntReadable(target)) {
		DissLog("apply reject: resolve/target");
		return false;
	}
	const char* tcn = EntNetClassName(targetIndex);
	const bool common = IsCommonInfectedClass(tcn) && !IsWitchClass(tcn);
	// Client lifeState/hp on Infected is unreliable (often still "alive" after death).
	// Do NOT gate dissolve on DissLooksAlive — that path was already proven dead.
	// Wrong-target safety is identity (hurt/Trace id + anchor glue), not corpse netvars.
	(void)trustExactId;
	(void)common;
	// Some servers expose no separate SI ragdoll, so the effect may target the
	// dead player pawn. Its userid + spawn epoch, not pointer equality, guards reuse.
	const bool playerPawn = ClientUxIsPlayerSlot(targetIndex) || ClientUxIsPlayerPawnClass(tcn);
	if (playerPawn) {
		if (DissTeam(target) != 3 || !DissPlayerLifeCurrent(playerUserId, playerSpawnEpoch)) {
			DissLog("apply reject: player");
			return false;
		}
	}
	if (DissIsFx(target) || DissTargetBusy(target)) {
		DissLog("apply reject: busy");
		return false;
	}
	const void* glow = DissGlowModel();
	void* storage = g_dissAlloc(kDissBytes);
	if (!storage) {
		DissLog("apply reject: alloc");
		return false;
	}
	void* fx = g_dissCtor(storage);
	if (!DissIsFx(fx)) {
		DissLog("constructor did not publish the dissolve vtable");
		return false;
	}
	void** vt = *(void***)fx;
	auto init = (bool (__thiscall*)(void*, const char*, int))vt[0x170 / 4];
	if (!IsExec((void*)init) || !init(fx, nullptr, 0)) {
		DissDeleteFx(fx);
		DissLog("model-less init failed");
		return false;
	}
	// Must SetParent to the corpse: sparks are emitted from parent hitboxes.
	// Skipping parent (previous light path) made Witch/CI dissolve invisible.
	if (glow && g_dissSetModel) g_dissSetModel(fx, glow);
	// Never AddFlags on player pawns — FL_DISSOLVING can stick across SI respawn.
	if (g_dissAddFlags
		&& !ClientUxIsPlayerSlot(targetIndex)
		&& !ClientUxIsPlayerPawnClass(tcn))
		g_dissAddFlags(target, 0x10000000);
	g_dissSetParent(fx, target, 0);
	void* net = (uint8_t*)fx + 8;
	if (!EntReadable(net)) {
		DissDeleteFx(fx);
		DissLog("apply reject: net");
		return false;
	}
	void** nvt = *(void***)net;
	auto onData = (void (__thiscall*)(void*, int))nvt[4];
	if (!IsExec((void*)onData)) {
		DissDeleteFx(fx);
		DissLog("apply reject: ondata");
		return false;
	}
	onData(net, 0);
	void** tvt = *(void***)target;
	auto getOrg = (const float* (__thiscall*)(void*))tvt[0x2C / 4];
	if (IsExec((void*)getOrg)) {
		const float* org = getOrg(target);
		if (org && PtrCommitted(org)) g_dissSetOrigin(fx, org);
	} else {
		float orgBuf[3];
		if (DissReadOrigin(target, orgBuf)) g_dissSetOrigin(fx, orgBuf);
	}
	const float nowT = EngClientCurTime();
	int ms = g_optClientDissolveMs;
	if (ms < kDissMsMin) ms = kDissMsMin;
	if (ms > kDissMsMax) ms = kDissMsMax;
	// Respect menu type + duration for everyone. Hitch control is defer/rate-limit only.
	const float scale = (float)ms / 550.f;
	DissWriteFloat(fx, kDissStart, nowT);
	DissWriteFloat(fx, kDissFadeInStart, 0.f);
	DissWriteFloat(fx, kDissFadeInLen, 0.45f * scale);
	DissWriteFloat(fx, kDissFadeModelStart, 0.02f * scale);
	DissWriteFloat(fx, kDissFadeModelLen, 0.28f * scale);
	DissWriteFloat(fx, kDissFadeOutStart, 0.02f * scale);
	DissWriteFloat(fx, kDissFadeOutLen, 0.35f * scale);
	DissWriteFloat(fx, kDissNextSpark, nowT + 0.06f);
	int* kind = (int*)((uint8_t*)fx + kDissType);
	int dtype = g_optClientDissolveType;
	if (dtype < 0) dtype = 0;
	if (dtype > 3) dtype = 3;
	if (PtrCommitted(kind)) *kind = dtype;
	uint8_t* flag = (uint8_t*)fx + 0x678;
	if (PtrCommitted(flag)) *flag = 0;
	if (playerPawn && !DissPlayerLifeCurrent(playerUserId, playerSpawnEpoch)) {
		DissDeleteFx(fx);
		return false;
	}
	if (g_dissSetEffect) g_dissSetEffect(target, fx);
	// Do not Think here — death-frame Think+DrawModel on SI hitboxes hitch hard.
	if (g_dissActiveN >= kDissActiveMax) {
		DissDeleteFx(fx);
		DissLog("apply reject: full");
		return false;
	}
	DissActive* slot = &g_dissActive[g_dissActiveN++];
	*slot = {};
	slot->fx = fx;
	// Skip DissFindIndex (up to 96 EntGet) on the hot apply path.
	slot->fxIndex = 0;
	slot->target = target;
	slot->targetIndex = targetIndex;
	slot->playerUserId = playerPawn ? playerUserId : 0;
	slot->playerSpawnEpoch = playerPawn ? playerSpawnEpoch : 0;
	slot->commonTarget = common;
	slot->expireAt = GetTickCount() + (DWORD)ms;
	if (g_offRenderMode >= 0 && g_offRenderMode <= 0x4000) {
		uint8_t* mode = (uint8_t*)target + g_offRenderMode;
		if (PtrCommitted(mode)) {
			slot->oldMode = *mode;
			slot->haveRender = true;
		}
	}
	if (g_offClrRender >= 0 && g_offClrRender <= 0x4000) {
		uint32_t* clr = (uint32_t*)((uint8_t*)target + g_offClrRender);
		if (PtrCommitted(clr)) slot->oldClr = *clr;
	}
	if (g_offEffects >= 0 && g_offEffects <= 0x4000) {
		int* fxFlags = (int*)((uint8_t*)target + g_offEffects);
		if (PtrCommitted(fxFlags)) slot->oldEffects = *fxFlags;
	}
	DissRemember(targetIndex, target);
	// Commons: never NODRAW (wrong near-matches → invisible living CI).
	// Player slots: never NODRAW (same hard rule as NoCorpse — see DissHideTarget).
	// Witch / high-index ragdolls may still be hidden.
	if (!common)
		DissHideTarget(slot);
	Log("dissolve: apply ok idx=%d exact=%d glow=%d", targetIndex, trustExactId ? 1 : 0, glow ? 1 : 0);
	return true;
}

static void DissRestoreTarget(const DissActive* slot) {
	if (!slot || !slot->haveRender || !slot->target) return;
	// Render snapshots belong to one player life. Never copy a dead-life snapshot
	// onto the same pawn after a player_spawn event.
	if (slot->playerUserId > 0
		&& !DissPlayerLifeCurrent(slot->playerUserId, slot->playerSpawnEpoch)) return;
	if (slot->targetIndex <= 0 || EntGet(slot->targetIndex) != slot->target) return;
	// Pointer equality alone does not identify a player life; the epoch guard above
	// prevents a death snapshot from being copied onto a respawned pawn.
	if (g_offRenderMode >= 0 && g_offRenderMode <= 0x4000) {
		uint8_t* mode = (uint8_t*)slot->target + g_offRenderMode;
		if (PtrCommitted(mode)) *mode = slot->oldMode;
	}
	if (g_offClrRender >= 0 && g_offClrRender <= 0x4000) {
		uint32_t* clr = (uint32_t*)((uint8_t*)slot->target + g_offClrRender);
		if (PtrCommitted(clr)) *clr = slot->oldClr;
	}
	if (g_offEffects >= 0 && g_offEffects <= 0x4000) {
		int* fxFlags = (int*)((uint8_t*)slot->target + g_offEffects);
		if (PtrCommitted(fxFlags)) *fxFlags = slot->oldEffects;
	}
}

static void DissHideTarget(const DissActive* slot) {
	if (!slot || !slot->target || slot->targetIndex <= 0) return;
	if (EntGet(slot->targetIndex) != slot->target) return;
	// Hard rule (same as ClientUxHideEntHard / NoCorpse): NEVER NODRAW slots 1–64
	// or TerrorPlayer pawns. Dead SI still occupy a player slot; hiding that pawn
	// made fast-respawn living SI invisible. DissLooksAlive cannot tell a corpse
	// from a recycled living pawn on the same pointer — do not rely on it here.
	if (ClientUxIsPlayerSlot(slot->targetIndex)) return;
	{
		const char* hn = EntNetClassName(slot->targetIndex);
		if (ClientUxIsPlayerPawnClass(hn)) return;
		// Hard rule: never NODRAW commons — wrong matches were turning living CI invisible.
		if (IsCommonInfectedClass(hn) && !IsWitchClass(hn))
			return;
	}
	if (g_offEffects >= 0 && g_offEffects <= 0x4000) {
		int* fxFlags = (int*)((uint8_t*)slot->target + g_offEffects);
		if (PtrCommitted(fxFlags)) *fxFlags |= kEfNoDraw;
	}
	if (g_offRenderMode >= 0 && g_offRenderMode <= 0x4000) {
		uint8_t* mode = (uint8_t*)slot->target + g_offRenderMode;
		if (PtrCommitted(mode)) *mode = (uint8_t)kRenderNone;
	}
}


// Acid outline moved to skeeto_acid_outline.cpp (true TU).
// Call sites keep using AcidOutline* / ClientUxAcidOutline* via skeeto_acid_outline.h.




void ClientUxDissolveDrop() {
	g_dissActiveN = 0;
	g_dissPendingN = 0;
	g_dissRecentN = 0;
	g_dissCiHurtN = 0;
	g_dissGlow = nullptr;
	g_dissGlowTried = false;
	g_dissWindowN = 0;
	g_dissTickN = 0;
	g_dissCiLastApplyAt = 0;
	g_dissPulseLeft = 0;
	g_dissPulseUntil = 0;
	if (g_dissBackend < 0) g_dissBackend = 0;
}

void ClientUxDissolveShutdown(bool restoreTargets) {
	const bool live = g_engine && EngInGame() && g_entlist;
	for (int i = 0; i < g_dissActiveN; ++i) {
		if (!live) continue;
		// Player targets are never hidden; their render snapshot is life-epoch guarded.
		if (restoreTargets || ClientUxIsPlayerSlot(g_dissActive[i].targetIndex)
			|| g_dissActive[i].playerUserId > 0)
			DissRestoreTarget(&g_dissActive[i]);
		else
			DissHideTarget(&g_dissActive[i]);
		DissDeleteFx(g_dissActive[i].fx);
	}
	g_dissActiveN = 0;
	g_dissPendingN = 0;
	g_dissRecentN = 0;
	g_dissCiHurtN = 0;
	g_dissPulseLeft = 0;
	g_dissPulseUntil = 0;
}

static bool DissReadCiOrigin(void* e, float out[3]) {
	const int off = (g_offOriginCommon >= 0 && g_offOriginCommon <= 0x4000)
		? g_offOriginCommon : g_offOrigin;
	if (!e || !out || off < 0 || off > 0x4000) return false;
	float* o = (float*)((uint8_t*)e + off);
	if (!PtrCommitted(o) || !PtrCommitted(o + 2)) return false;
	out[0] = o[0]; out[1] = o[1]; out[2] = o[2];
	return out[0] == out[0] && out[1] == out[1] && out[2] == out[2];
}

void DissCiHurtNote(int ent, void* ptr) {
	if (ent <= 0 || !ptr || ClientUxIsPlayerSlot(ent)) return;
	const DWORD now = GetTickCount();
	for (int i = 0; i < g_dissCiHurtN; ++i) {
		if (g_dissCiHurt[i].idx != ent) continue;
		// Shotgun pellet storm (mirror CI hit feedback 70ms): keep the slot fresh but
		// Avoid repeated origin reads for the same traced CI candidate.
		if ((LONG)(now - g_dissCiHurt[i].at) < 70) {
			g_dissCiHurt[i].ptr = ptr;
			g_dissCiHurt[i].at = now;
			return;
		}
		g_dissCiHurt[i].ptr = ptr;
		g_dissCiHurt[i].at = now;
		g_dissCiHurt[i].haveOrg = DissReadCiOrigin(ptr, g_dissCiHurt[i].org);
		return;
	}
	if (g_dissCiHurtN >= kDissCiHurtMax) {
		memmove(g_dissCiHurt, g_dissCiHurt + 1, (kDissCiHurtMax - 1) * sizeof(DissCiHurt));
		g_dissCiHurtN = kDissCiHurtMax - 1;
	}
	DissCiHurt* h = &g_dissCiHurt[g_dissCiHurtN++];
	*h = {};
	h->idx = ent;
	h->ptr = ptr;
	h->at = now;
	h->haveOrg = DissReadCiOrigin(ptr, h->org);
}

static void DissEnqueue(int kind, int id, bool heavy = false, int playerUserId = 0) {
	const bool want = (kind == 1) ? DissSiWanted() : DissCiWanted();
	if (!want || id <= 0 || g_dissPendingN >= kDissPendingMax) return;
	void* e = EntGet(id);
	unsigned int playerSpawnEpoch = 0;
	if (kind == 1) {
		// Caller passes an entity index (not userid); SI also captures its spawn epoch.
		if (!EntReadable(e) || DissTeam(e) != 3 || playerUserId <= 0) return;
		playerSpawnEpoch = DissPlayerLifeEpoch(playerUserId, true);
		for (int i = 0; i < g_dissPendingN; ++i) {
			if (g_dissPending[i].kind != 1) continue;
			if (g_dissPending[i].playerUserId == playerUserId
				&& g_dissPending[i].playerSpawnEpoch == playerSpawnEpoch
				&& (g_dissPending[i].id == id || g_dissPending[i].expect == e)) return;
		}
	} else {
		for (int i = 0; i < g_dissPendingN; ++i)
			if (g_dissPending[i].kind == kind && g_dissPending[i].id == id) return;
		if (kind == 2 && !EntReadable(e)) return; // caller should DissEnqueueAt(victim_*)
	}
	DissPending* p = &g_dissPending[g_dissPendingN++];
	*p = {};
	p->kind = kind;
	p->id = id;
	p->playerUserId = kind == 1 ? playerUserId : 0;
	p->playerSpawnEpoch = kind == 1 ? playerSpawnEpoch : 0;
	p->heavy = heavy;
	p->expect = (kind == 1 || kind == 2) ? e : nullptr;
	if (kind == 2) {
		if (DissReadCiOrigin(e, p->origin) || DissReadOrigin(e, p->origin))
			p->haveOrigin = true;
	} else if (DissReadOrigin(e, p->origin)) {
		p->haveOrigin = true;
	}
	const DWORD t = GetTickCount();
	const DWORD defer = (kind == 3) ? 50u : (kind == 2 ? 16u : 32u);
	p->nextAt = t + defer;
	p->bornAt = t;
	Log("dissolve: enqueue kind=%d id=%d heavy=%d origin=%d pending=%d",
		kind, id, heavy ? 1 : 0, p->haveOrigin ? 1 : 0, g_dissPendingN);
}

static void DissEnqueueAt(int kind, float x, float y, float z, bool heavy = false) {
	const bool want = (kind == 1) ? DissSiWanted() : DissCiWanted();
	if (!want || g_dissPendingN >= kDissPendingMax) return;
	for (int i = 0; i < g_dissPendingN; ++i) {
		if (g_dissPending[i].kind != kind || !g_dissPending[i].haveOrigin) continue;
		const float dx = g_dissPending[i].origin[0] - x;
		const float dy = g_dissPending[i].origin[1] - y;
		const float dz = g_dissPending[i].origin[2] - z;
		if (dx * dx + dy * dy + dz * dz <= 64.f * 64.f) return; // same death
	}
	DissPending* p = &g_dissPending[g_dissPendingN++];
	*p = {};
	p->kind = kind;
	p->id = 0;
	p->haveOrigin = true;
	p->heavy = heavy;
	p->origin[0] = x;
	p->origin[1] = y;
	p->origin[2] = z;
	const DWORD t = GetTickCount();
	p->nextAt = t + ((kind == 3) ? 50u : 16u);
	p->bornAt = t;
	Log("dissolve: enqueue kind=%d at=%.0f,%.0f,%.0f heavy=%d pending=%d",
		kind, x, y, z, heavy ? 1 : 0, g_dissPendingN);
}

void ClientUxDissolveOnPlayerSpawn(void* ev) {
	if (!ev) return;
	const int userid = EvInt(ev, "userid");
	if (userid > 0 && DissPlayerLifeTracked(userid))
		DissPlayerLifeAdvance(userid);
}

static int DissCiHurtTake(float x, float y, float z, bool haveVictim) {
	const DWORD now = GetTickCount();
	int best = 0;
	DWORD bestAt = 0;
	float bestD = 160.f * 160.f;
	int recent = 0;
	DWORD recentAt = 0;
	int w = 0;
	for (int i = 0; i < g_dissCiHurtN; ++i) {
		DissCiHurt h = g_dissCiHurt[i];
		if ((LONG)(now - h.at) > 900) continue;
		void* e = EntGet(h.idx);
		const bool same = (e == h.ptr);
		if (same || h.haveOrg)
			g_dissCiHurt[w++] = h;
		if ((LONG)(now - h.at) > 700) continue;
		float ox = h.org[0], oy = h.org[1], oz = h.org[2];
		bool have = h.haveOrg;
		if (same) {
			float cur[3];
			if (DissReadCiOrigin(e, cur)) {
				ox = cur[0]; oy = cur[1]; oz = cur[2];
				have = true;
			}
		}
		if (!haveVictim) {
			if ((LONG)(now - h.at) <= 400 && (!recent || (LONG)(h.at - recentAt) >= 0)) {
				recent = h.idx;
				recentAt = h.at;
			}
			continue;
		}
		if (!have) continue;
		const float dx = ox - x, dy = oy - y, dz = oz - z;
		const float d = dx * dx + dy * dy + dz * dz;
		if (d > bestD) continue;
		if (!best || d < bestD - 1.f || (d <= bestD && (LONG)(h.at - bestAt) >= 0)) {
			best = h.idx; bestAt = h.at; bestD = d;
		}
	}
	g_dissCiHurtN = w;
	return haveVictim ? best : recent;
}

// Unified zombie_death path (verified listen + remote coop).
// victim = entity index; attacker = entity index (not userid).
// Sole source for corpse dissolve and no-corpse clear (CI / Witch / SI / Tank).
void ClientUxOnZombieDeath(void* ev) {
	if (!ev) return;
	const int attacker = EvInt(ev, "attacker", 0);
	const int victim = EvInt(ev, "victim", 0);
	if (victim <= 0 || victim >= 2048) return;

	const char* cn = EntNetClassName(victim);
	if (!cn || !cn[0]) return;

	enum { kNone, kCi, kWitch, kSi } kind = kNone;
	if (IsWitchClass(cn)) kind = kWitch;
	else if (!_stricmp(cn, "Infected") || !_stricmp(cn, "C_Infected")) kind = kCi;
	else if (!_stricmp(cn, "Tank") || !_stricmp(cn, "Boomer") || !_stricmp(cn, "Hunter")
		|| !_stricmp(cn, "Smoker") || !_stricmp(cn, "Jockey") || !_stricmp(cn, "Charger")
		|| !_stricmp(cn, "Spitter"))
		kind = kSi;
	else
		return;

	const int local = EngLocal();
	const bool localKill = local > 0 && attacker == local;

	if (kind == kCi) {
		if (DissCiWanted() && localKill)
			DissEnqueue(2, victim, true);
		if (g_optClientNoCorpseCi && !ClientUxIsPlayerSlot(victim)) {
			ClientUxTrackCorpse(victim, 2500, false);
			ClientUxArmRagdollPulse();
			ClientUxArmNoCorpseDestroy();
		}
		return;
	}
	if (kind == kWitch) {
		if (DissCiWanted())
			DissEnqueue(3, victim, true);
		if (g_optClientNoCorpseCi && !ClientUxIsPlayerSlot(victim)) {
			ClientUxTrackCorpse(victim, 2500, false);
			ClientUxArmRagdollPulse();
			ClientUxArmNoCorpseDestroy();
		}
		return;
	}
	// SI / Tank: never hide player slots 1-64.
	if (DissSiWanted() && localKill) {
		PlayerInfo pi{};
		if (EngPlayerInfo(victim, &pi) && pi.userid > 0)
			DissEnqueue(1, victim, false, pi.userid);
	}
	if (g_optClientNoCorpseSi) {
		ClientUxArmRagdollPulse();
		ClientUxArmNoCorpseDestroy();
	}
}

static bool DissRagdollNet(const char* cn) {
	if (ClientUxIsClientRagdollClass(cn)) return true;
	if (!cn || !cn[0]) return false;
	if (!_stricmp(cn, "CCSRagdoll") || !_stricmp(cn, "C_CSRagdoll")) return true;
	for (const char* p = cn; *p; ++p) {
		if ((p[0] == 'r' || p[0] == 'R') && _strnicmp(p, "ragdoll", 7) == 0)
			return true;
	}
	return false;
}

static bool DissNear(const float* a, const float* b) {
	const float dx = a[0] - b[0];
	const float dy = a[1] - b[1];
	const float dz = a[2] - b[2];
	return dx * dx + dy * dy + dz * dz <= 384.f * 384.f;
}

// Hide at most ONE leftover client ragdoll near the dissolve target.
// Never hide Infected class entities here — wrong lifeState would make living commons vanish.
static bool DissHideOneRagdollNear(const float* origin, void* except, float maxDist) {
	if (!origin || !g_entlist || maxDist <= 0.f) return false;
	const float maxD2 = maxDist * maxDist;
	int hi = EntHighestIndex();
	if (hi > 2048) hi = 2048;
	int lo = hi > 64 ? hi - 64 : 1;
	if (lo < 1) lo = 1;
	int bestIdx = -1;
	void* bestE = nullptr;
	float bestD = maxD2;
	for (int i = hi; i >= lo; --i) {
		if (ClientUxIsPlayerSlot(i)) continue;
		void* e = EntGet(i);
		if (!e || e == except || !EntReadable(e) || DissIsFx(e)) continue;
		const char* cn = EntNetClassName(i);
		if (!DissRagdollNet(cn)) continue;
		if (IsCommonInfectedClass(cn) || IsWitchClass(cn)) continue;
		float o[3];
		if (!DissReadOrigin(e, o)) continue;
		const float dx = origin[0] - o[0];
		const float dy = origin[1] - o[1];
		const float dz = origin[2] - o[2];
		const float d = dx * dx + dy * dy + dz * dz;
		if (d > bestD) continue;
		bestD = d;
		bestIdx = i;
		bestE = e;
	}
	if (!bestE || bestIdx <= 0) return false;
	if (g_offEffects >= 0 && g_offEffects <= 0x4000) {
		int* fxFlags = (int*)((uint8_t*)bestE + g_offEffects);
		if (PtrCommitted(fxFlags)) *fxFlags |= kEfNoDraw;
	}
	if (g_offRenderMode >= 0 && g_offRenderMode <= 0x4000) {
		uint8_t* mode = (uint8_t*)bestE + g_offRenderMode;
		if (PtrCommitted(mode)) *mode = (uint8_t)kRenderNone;
	}
	return true;
}

static void DissHideNearOrigin(const float* origin, void* except) {
	DissHideOneRagdollNear(origin, except, 128.f);
}

static void DissArmRagPulse(const float* origin) {
	if (!origin) return;
	g_dissPulseOrg[0] = origin[0];
	g_dissPulseOrg[1] = origin[1];
	g_dissPulseOrg[2] = origin[2];
	const DWORD now = GetTickCount();
	g_dissPulseUntil = now + 450;
	g_dissPulseNextAt = now + 50;
	g_dissPulseLeft = 5;
}

static void DissPumpRagPulse(DWORD now) {
	if (g_dissPulseLeft <= 0) return;
	if ((LONG)(now - g_dissPulseUntil) >= 0) {
		g_dissPulseLeft = 0;
		return;
	}
	if ((LONG)(now - g_dissPulseNextAt) < 0) return;
	g_dissPulseNextAt = now + 80;
	--g_dissPulseLeft;
	// One hide attempt per pulse tick; stop early once a ragdoll was found.
	if (DissHideOneRagdollNear(g_dissPulseOrg, nullptr, 160.f))
		g_dissPulseLeft = 0;
}


static bool DissRagdollVt(void* e) {
	if (!e || !EntReadable(e) || g_dissRagdollVtN <= 0) return false;
	void** vt = *(void***)e;
	for (int i = 0; i < g_dissRagdollVtN; ++i)
		if (vt == g_dissRagdollVt[i]) return true;
	return false;
}


// Ragdoll only near death anchor. Never "nearest living Infected" — that is the invisible-enemy bug.
// Client cannot reliably tell Infected dead vs alive via lifeState/hp.
static int DissNearestRagAt(const float* org, float maxDist) {
	if (!org || maxDist <= 0.f || !g_entlist) return 0;
	const float maxD = maxDist * maxDist;
	int hi = EntHighestIndex();
	if (hi > 2048) hi = 2048;
	if (hi < 65) return 0;
	int best = 0;
	float bestD = maxD;
	int budget = 192; // was 768; multi-kill miss path hitch
	for (int i = hi; i >= 65 && budget > 0; --i, --budget) {
		if (ClientUxIsPlayerSlot(i)) continue;
		void* e = EntGet(i);
		if (!e) continue;
		if (!EntReadable(e) || DissIsFx(e) || DissTargetBusy(e)) continue;
		float o[3];
		if (!DissReadOrigin(e, o) && !DissReadCiOrigin(e, o)) continue;
		const float dx = o[0] - org[0], dy = o[1] - org[1], dz = o[2] - org[2];
		const float d = dx * dx + dy * dy + dz * dz;
		if (d > bestD) continue;
		const char* cn = EntNetClassName(i);
		if (!DissRagdollNet(cn) && !DissRagdollVt(e)) continue;
		if (IsCommonInfectedClass(cn) || IsWitchClass(cn)) continue;
		bestD = d;
		best = i;
	}
	return best;
}

// Like cfg: alias st "cl_destroy_ragdolls; wait 50; st".
// Must use ClientCmd_Unrestricted: ClientCmd silently drops this command even after
// UnlockConCommand (log showed option on + dissolve working, but never a successful
// UnlockCmd(cl_destroy_ragdolls) fire path that cleared ragdolls).
void ClientUxDissolveRagCleanPump() {
	if (!g_optClientDissolveRagClean) {
		g_dissRagCleanNextAt = 0;
		return;
	}
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
		|| !g_engine || !EngInGame()) {
		g_dissRagCleanNextAt = 0;
		return;
	}
	const DWORD now = GetTickCount();
	if (g_dissRagCleanNextAt && (LONG)(now - g_dissRagCleanNextAt) < 0)
		return;
	g_dissRagCleanNextAt = now + kDissRagCleanIntervalMs;
	ClientUxFireDestroyRagdolls();
	static int s_fireLog = 12;
	if (s_fireLog > 0) {
		--s_fireLog;
		Log("dissolve-rag-clean: Unrestricted cl_destroy_ragdolls");
	}
}

void ClientUxDissolvePump() {
	if (!DissAnyWanted() && g_dissActiveN == 0 && g_dissPendingN == 0)
		return;
	if (!DissAnyWanted()
		|| (DissSiWanted() && g_optClientNoCorpseSi)
		|| (DissCiWanted() && g_optClientNoCorpseCi)) {
		if (g_dissActiveN || g_dissPendingN) ClientUxDissolveShutdown(true);
		return;
	}
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
		|| !g_engine || !EngInGame() || !g_entlist) {
		if (g_dissActiveN || g_dissPendingN) ClientUxDissolveShutdown(false);
		return;
	}
	const DWORD now = GetTickCount();
	int w = 0;
	for (int i = 0; i < g_dissActiveN; ++i) {
		DissActive slot = g_dissActive[i];
		if (slot.playerUserId > 0
			&& !DissPlayerLifeCurrent(slot.playerUserId, slot.playerSpawnEpoch)) {
			// A respawn reused this player pawn. Remove the old effect without
			// restoring render values captured from its previous life.
			DissDeleteFx(slot.fx);
			continue;
		}
		const bool alive = DissIsFx(slot.fx)
			&& (slot.fxIndex <= 0 || EntGet(slot.fxIndex) == slot.fx);
		const bool sameTarget = slot.target && slot.targetIndex > 0
			&& EntGet(slot.targetIndex) == slot.target;
		const bool playerPawn = sameTarget
			&& (slot.playerUserId > 0 || ClientUxIsPlayerSlot(slot.targetIndex));
		if (!alive) {
			if (playerPawn)
				DissRestoreTarget(&slot);
			else
				DissHideTarget(&slot);
			continue;
		}
		if ((LONG)(now - slot.expireAt) >= 0) {
			if (playerPawn)
				DissRestoreTarget(&slot);
			else
				DissHideTarget(&slot);
			DissDeleteFx(slot.fx);
			continue;
		}
		// No manual Think — engine ClientThink is enough; calling it from Paint hitch.
		g_dissActive[w++] = slot;
	}
	g_dissActiveN = w;
	if (g_dissPendingN <= 0) return;
	if (!ClientUxDissolveResolve()) {
		g_dissPendingN = 0;
		return;
	}
	if (now != g_dissTick) {
		g_dissTick = now;
		g_dissTickN = 0;
	}
	if ((LONG)(now - g_dissWindowAt) > 100) {
		g_dissWindowAt = now;
		g_dissWindowN = 0;
	}
	int ciActiveN = 0;
	for (int a = 0; a < g_dissActiveN; ++a)
		if (g_dissActive[a].commonTarget) ++ciActiveN;

	struct Cand {
		int idx;
		void* ent;
		float origin[3];
		bool haveOrigin;
	};
	Cand cands[16]{};
	int nc = 0;
	int hi = EntHighestIndex();
	if (hi > 2048) hi = 2048;
	// Cand list is a bounded, typed ragdoll backup for SI/Witch. CI never pays for a wide scan here.
	bool wantCandScan = false;
	for (int i = 0; i < g_dissPendingN; ++i) {
		const DissPending& it = g_dissPending[i];
		if ((LONG)(now - it.nextAt) < 0) continue;
		if (it.kind == 1 || it.kind == 3)
			wantCandScan = true;
	}
	if (hi > 0 && wantCandScan) {
		// Plan + Necola recipe: HighestIndex tail ≤64, empty early-out, class after.
		int lo = hi > 64 ? hi - 64 : 1;
		if (lo < 1) lo = 1;
		for (int i = hi; i >= lo && nc < 16; --i) {
			if (ClientUxIsPlayerSlot(i)) continue;
			void* e = EntGet(i);
			if (!e) continue;
			if (!EntReadable(e) || DissIsFx(e) || DissTargetBusy(e)) continue;
			const char* cn = EntNetClassName(i);
			if (!DissRagdollNet(cn)) continue;
			cands[nc].idx = i;
			cands[nc].ent = e;
			cands[nc].haveOrigin = DissReadOrigin(e, cands[nc].origin);
			++nc;
		}
	}

	int pw = 0;
	for (int i = 0; i < g_dissPendingN; ++i) {
		DissPending item = g_dissPending[i];
		const DWORD lifeMs = (item.kind == 1) ? kDissSiPendingLifeMs
			: ((item.kind == 2) ? 900u : 1200u);
		const int tryCap = (item.kind == 1) ? 10 : ((item.kind == 2) ? 8 : 20);
		if ((LONG)(now - item.bornAt) > (LONG)lifeMs || item.tries >= tryCap)
			continue;
		if ((LONG)(now - item.nextAt) < 0) {
			g_dissPending[pw++] = item;
			continue;
		}
		// CI create budget before any expensive match/scan — defer only.
		if (item.kind == 2) {
			if (!DissCiWanted() || !item.haveOrigin) continue;
			if (ciActiveN >= kDissCiActiveMax
				|| g_dissActiveN >= kDissActiveMax
				|| g_dissTickN >= 1
				|| g_dissWindowN >= 1
				|| (g_dissCiLastApplyAt
					&& (LONG)(now - g_dissCiLastApplyAt) < (LONG)kDissCiMinGapMs)) {
				DWORD due = now + 40u;
				if (g_dissCiLastApplyAt) {
					const DWORD gapDue = g_dissCiLastApplyAt + kDissCiMinGapMs;
					if ((LONG)(gapDue - due) > 0) due = gapDue;
				}
				item.nextAt = due;
				g_dissPending[pw++] = item;
				continue;
			}
		}
		void* chosen = nullptr;
		int chosenIdx = 0;
		auto pickNear = [&](float maxDist) -> int {
			// Only typed ragdolls qualify; client life/health fields cannot prove a corpse.
			int best = -1;
			float bestD = maxDist * maxDist;
			if (!item.haveOrigin || maxDist <= 0.f) return -1;
			for (int c = 0; c < nc; ++c) {
				if (DissTargetBusy(cands[c].ent) || !cands[c].haveOrigin) continue;
				const float dx = item.origin[0] - cands[c].origin[0];
				const float dy = item.origin[1] - cands[c].origin[1];
				const float dz = item.origin[2] - cands[c].origin[2];
				const float d = dx * dx + dy * dy + dz * dz;
				if (d <= bestD) {
					bestD = d;
					best = c;
				}
			}
			return best;
		};
		if (item.kind == 1) {
			if (!DissSiWanted()) continue;
			// The event-time pointer is an extra guard; userid + spawn epoch catches
			// the same pointer reused for a later player life.
			if (!item.expect || item.id <= 0 || item.playerUserId <= 0
				|| !DissPlayerLifeCurrent(item.playerUserId, item.playerSpawnEpoch)) continue;
			void* pawn = EntGet(item.id);
			if (pawn != item.expect) continue; // recycled — miss rather than NODRAW living SI
			const int team = DissTeam(pawn);
			if (team == 2) continue;
			if (team == 3 && EntReadable(pawn)) {
				// Death-frame lifeState often still "alive". Only reject when the
				// same pointer looks alive well after the death enqueue (respawn reuse).
				if (DissLooksAlive(pawn, false) && (LONG)(now - item.bornAt) > 150)
					continue;
				if (!item.haveOrigin && DissReadOrigin(pawn, item.origin))
					item.haveOrigin = true;
				if (!DissTargetBusy(pawn)) {
					chosen = pawn;
					chosenIdx = item.id;
				}
			}
			// Distance-limited ragdoll backup only. No "any ragdoll" fallback.
			if (!chosen && item.haveOrigin) {
				const int best = pickNear(192.f);
				if (best >= 0) {
					chosen = cands[best].ent;
					chosenIdx = cands[best].idx;
				}
			}
		} else if (item.kind == 2) {
			// Identity only — never "nearest Infected" (picks living neighbors → invisible enemy).
			// Client lifeState cannot prove dead; trust hurt/Trace id glued to death anchor,
			// else a ragdoll at the anchor. Miss if neither.
			auto glued = [&](void* e) -> bool {
				float o[3];
				if (!DissReadCiOrigin(e, o) && !DissReadOrigin(e, o)) return false;
				const float dx = o[0] - item.origin[0];
				const float dy = o[1] - item.origin[1];
				const float dz = o[2] - item.origin[2];
				return dx * dx + dy * dy + dz * dz <= 96.f * 96.f;
			};
			int idx = 0;
			if (item.id > 0) {
				void* e0 = EntGet(item.id);
				if (e0 && (!item.expect || e0 == item.expect) && EntReadable(e0)
					&& !ClientUxIsPlayerSlot(item.id) && !DissTargetBusy(e0)) {
					const char* cn0 = EntNetClassName(item.id);
					if (IsCommonInfectedClass(cn0) && !IsWitchClass(cn0) && glued(e0))
						idx = item.id;
				}
			}
			if (idx <= 0) {
				const int hurt = DissCiHurtTake(item.origin[0], item.origin[1], item.origin[2], true);
				void* he = hurt > 0 ? EntGet(hurt) : nullptr;
				if (he && EntReadable(he) && !ClientUxIsPlayerSlot(hurt) && !DissTargetBusy(he)) {
					const char* hcn = EntNetClassName(hurt);
					if (IsCommonInfectedClass(hcn) && !IsWitchClass(hcn) && glued(he))
						idx = hurt;
				}
			}
			// Ragdoll scan only when cheap identity missed (budget already gated above).
			if (idx <= 0)
				idx = DissNearestRagAt(item.origin, 128.f);
			void* e = idx > 0 ? EntGet(idx) : nullptr;
			if (e && EntReadable(e) && !DissTargetBusy(e)) {
				chosen = e;
				chosenIdx = idx;
				item.id = idx;
				item.expect = e;
				item.heavy = true; // exact kill id / ragdoll at death — OK even if lifeState lags
			}
			if (!chosen) {
				if (item.tries < 4) {
					++item.tries;
					item.nextAt = now + 40u;
					g_dissPending[pw++] = item;
				}
				continue; // miss — do not grab a living neighbor
			}
		} else if (item.kind == 3) {
			if (!DissCiWanted()) continue;
			if (item.id > 0) {
				void* e = EntGet(item.id);
				if (EntReadable(e) && !DissTargetBusy(e)) {
					if (!item.haveOrigin && DissReadOrigin(e, item.origin))
						item.haveOrigin = true;
					chosen = e;
					chosenIdx = item.id;
				}
			}
			if (!chosen && item.haveOrigin) {
				const int best = pickNear(128.f);
				if (best >= 0) {
					chosen = cands[best].ent;
					chosenIdx = cands[best].idx;
				}
			}
		}
		// 1 new DissApply / Paint. CI also gated by kDissCiMinGapMs / kDissCiActiveMax above.
		const int tickCap = 1;
		const int windowCap = 1;
		if (chosen && g_dissActiveN < kDissActiveMax
			&& g_dissTickN < tickCap && g_dissWindowN < windowCap) {
			if (item.kind == 2 && ciActiveN >= kDissCiActiveMax) {
				item.nextAt = now + 40u;
				g_dissPending[pw++] = item;
				continue;
			}
			const bool trustExact = (item.kind == 2) ? item.heavy
				: (item.id > 0 && chosenIdx == item.id);
			if (DissApply(chosen, chosenIdx, trustExact,
				item.playerUserId, item.playerSpawnEpoch)) {
				++g_dissTickN;
				++g_dissWindowN;
				if (item.kind == 2) {
					g_dissCiLastApplyAt = now;
					++ciActiveN;
					for (int j = i + 1; j < g_dissPendingN; ++j) {
						DissPending& o = g_dissPending[j];
						if (o.kind != 2) continue;
						if (o.id > 0 && item.id > 0 && o.id == item.id) {
							o.tries = 99;
							continue;
						}
						if (!item.haveOrigin || !o.haveOrigin) continue;
						const float dx = o.origin[0] - item.origin[0];
						const float dy = o.origin[1] - item.origin[1];
						const float dz = o.origin[2] - item.origin[2];
						if (dx * dx + dy * dy + dz * dz <= 64.f * 64.f)
							o.tries = 99;
					}
				}
				continue;
			}
			DissLog("apply failed");
			if (item.kind == 2) continue; // one death → one apply attempt
		} else if (chosen) {
			g_dissPending[pw++] = item; // rate-limited: keep without burning tries
			continue;
		} else if (!chosen && item.tries == 0) {
			Log("dissolve: no target kind=%d id=%d cands=%d haveOrigin=%d",
				item.kind, item.id, nc, item.haveOrigin ? 1 : 0);
		}
		if (item.kind == 2) continue; // CI handled above (retry≤1 or drop)
		++item.tries;
		item.nextAt = now + 80u;
		if (item.tries < tryCap && (LONG)(now - item.bornAt) <= (LONG)lifeMs)
			g_dissPending[pw++] = item;
	}
	g_dissPendingN = pw;
}

void ClientUxPaintNoCorpse() {
	const bool noCorpse = g_optClientNoCorpseSi || g_optClientNoCorpseCi;
	const bool dissHide = DissAnyWanted() && (g_noCorpseN > 0 || g_noCorpseRagLeft > 0);
	if (!noCorpse && !dissHide) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || !g_entlist) return;

	const DWORD now = GetTickCount();

	int w = 0;
	for (int i = 0; i < g_noCorpseN; ++i) {
		const int ent = g_noCorpseEnt[i];
		void* expect = g_noCorpsePtr[i];
		void* e = EntGet(ent);
		const bool si = g_noCorpseIsSi[i];
		const bool expired = now > g_noCorpseUntil[i];
		if (ClientUxIsPlayerSlot(ent))
			continue;
		const char* cn = EntNetClassName(ent);
		if (ClientUxIsPlayerPawnClass(cn))
			continue;
		const bool rag = ClientUxIsClientRagdollClass(cn);
		const bool kindOff = rag
			? (!g_optClientNoCorpseSi && !g_optClientNoCorpseCi && !DissAnyWanted())
			: (si ? (!g_optClientNoCorpseSi && !DissSiWanted())
				: (!g_optClientNoCorpseCi && !DissCiWanted()));
		if (!e || e != expect || expired || kindOff || !ClientUxStillCorpse(ent, expect, si)) {
			if (e) ClientUxUnhideEnt(e);
			continue;
		}
		ClientUxHideEntHard(e, ent);
		g_noCorpseEnt[w] = ent;
		g_noCorpsePtr[w] = expect;
		g_noCorpseUntil[w] = g_noCorpseUntil[i];
		g_noCorpseIsSi[w] = si;
		++w;
	}
	g_noCorpseN = w;

	// After a death: at most 3 pulses, newest 48 slots, indices 65+. Budget ~48
	// EntNetClassName calls, not a full entlist walk.
	if (g_noCorpseRagLeft > 0 && now >= g_noCorpseRagNextAt) {
		--g_noCorpseRagLeft;
		g_noCorpseRagNextAt = now + 90;
		int hi = EntHighestIndex();
		if (hi > 2048) hi = 2048;
		if (hi >= 65) {
			int lo = (hi > 48) ? (hi - 48) : 65;
			if (lo < 65) lo = 65;
			for (int i = lo; i <= hi; ++i) {
				if (ClientUxIsPlayerSlot(i)) continue;
				const char* cn = EntNetClassName(i);
				if (!ClientUxIsClientRagdollClass(cn)) continue;
				void* e = EntGet(i);
				if (!e) continue;
				const bool infectedRag = ClientUxIsInfectedRagdollClass(cn);
				if (infectedRag) {
					if (!g_optClientNoCorpseCi && !DissCiWanted()) continue;
					ClientUxTrackCorpse(i, 2500, false);
				} else {
					if (!g_optClientNoCorpseSi && !DissSiWanted()) continue;
					ClientUxTrackCorpse(i, 2500, true);
				}
			}
		}
	}
}

#include "settings/skeeto_settings_registry.h"

static bool g_loadHadDissolveCiKey = false;

void NoCorpseSettingsResetDefaults() {
	g_optClientNoCorpseSi = false;
	g_optClientNoCorpseCi = false;
	g_optClientCorpseDissolve = false;
	g_optClientCorpseDissolveCi = false;
	g_optClientDissolveRagClean = false;
	g_dissRagCleanNextAt = 0;
	g_optClientDissolveType = 2;
	g_optClientDissolveMs = 550;
	g_optIncapRoll = false;
	g_optScorch = false;
}

void NoCorpseSettingsLoadBegin() {
	g_loadHadDissolveCiKey = false;
}
bool NoCorpseHadDissolveCiKey() {
	return g_loadHadDissolveCiKey;
}

static void NoCorpseSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_no_corpse_si=%d\n", g_optClientNoCorpseSi ? 1 : 0);
	fprintf(f, "client_no_corpse_ci=%d\n", g_optClientNoCorpseCi ? 1 : 0);
	fprintf(f, "client_corpse_dissolve=%d\n", g_optClientCorpseDissolve ? 1 : 0);
	fprintf(f, "client_corpse_dissolve_ci=%d\n", g_optClientCorpseDissolveCi ? 1 : 0);
	fprintf(f, "client_corpse_dissolve_type=%d\n", g_optClientDissolveType);
	fprintf(f, "client_corpse_dissolve_ms=%d\n", g_optClientDissolveMs);
	fprintf(f, "client_dissolve_rag_clean=%d\n", g_optClientDissolveRagClean ? 1 : 0);
	fprintf(f, "script_incap_roll=%d\n", g_optIncapRoll ? 1 : 0);
	fprintf(f, "script_scorch=%d\n", g_optScorch ? 1 : 0);
}
static void NoCorpseSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "client_no_corpse_si") && sscanf(value, "%d", &v) == 1)
		g_optClientNoCorpseSi = v != 0;
	else if (!_stricmp(key, "client_no_corpse_ci") && sscanf(value, "%d", &v) == 1)
		g_optClientNoCorpseCi = v != 0;
	else if (!_stricmp(key, "client_corpse_dissolve") && sscanf(value, "%d", &v) == 1)
		g_optClientCorpseDissolve = v != 0;
	else if (!_stricmp(key, "client_corpse_dissolve_ci") && sscanf(value, "%d", &v) == 1) {
		g_optClientCorpseDissolveCi = v != 0;
		g_loadHadDissolveCiKey = true;
	} else if (!_stricmp(key, "client_corpse_dissolve_type") && sscanf(value, "%d", &v) == 1) {
		if (v < 0) v = 0;
		if (v > 3) v = 3;
		g_optClientDissolveType = v;
	} else if (!_stricmp(key, "client_corpse_dissolve_ms") && sscanf(value, "%d", &v) == 1) {
		if (v < kDissMsMin) v = kDissMsMin;
		if (v > kDissMsMax) v = kDissMsMax;
		g_optClientDissolveMs = v;
	} else if (!_stricmp(key, "client_dissolve_rag_clean") && sscanf(value, "%d", &v) == 1)
		g_optClientDissolveRagClean = v != 0;
	else if (!_stricmp(key, "script_incap_roll") && sscanf(value, "%d", &v) == 1)
		g_optIncapRoll = v != 0;
	else if (!_stricmp(key, "script_scorch") && sscanf(value, "%d", &v) == 1)
		g_optScorch = v != 0;
}
struct NoCorpseSettingsReg {
	NoCorpseSettingsReg() {
		SkeetoSettingsRegister({ "no_corpse", &NoCorpseSettingsSave, &NoCorpseSettingsLoad, &NoCorpseSettingsResetDefaults });
	}
};
static NoCorpseSettingsReg g_noCorpseSettingsReg;
