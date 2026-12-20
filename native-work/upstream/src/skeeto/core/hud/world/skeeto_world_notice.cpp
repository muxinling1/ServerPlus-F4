#include "settings/skeeto_hud_gate_settings.h"
#include "shared/skeeto_animation_clock.h"
#include "hud/shared/skeeto_interaction_skin.h"
#include "hud/ammo/skeeto_overlay_frame.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "hud/satellite/skeeto_hud.h"
#include "hud/world/skeeto_world_notice_boss.h"
#include "hud/world/skeeto_tank_rock_path.h"
#include "hud/satellite/skeeto_satellite_hud_paint.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/helpers/skeeto_memread.h"
#include "hud/team/skeeto_mate_alert.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_trace_types.h"
#include "clientux/system/skeeto_script_extras_externs.h"
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdio>

// World notices, pin/rescue tracking, airborne/charger helpers.
unsigned g_worldNoticeTextureStyles = kWorldNoticeAllTextures;
int g_worldInteractionStyle = interaction_hud::kDefaultStyle;
bool g_optWorldRockSkeet = false;
static WorldInfectedNoticeState g_worldRockSkeet{};
static bool g_worldRockSkeetAnchored = false;

void WorldNoticeSetRockSkeet(const float* world) {
	const DWORD now = SkeetoAnimationMs();
	g_worldRockSkeet.until = now + 2000u;
	g_worldRockSkeetAnchored = world != nullptr;
	if (world) memcpy(g_worldRockSkeet.world, world, sizeof(g_worldRockSkeet.world));
}

void WorldNoticeClearRockSkeet() {
	TankRockSkeetClear();
	g_worldRockSkeet = {};
	g_worldRockSkeetAnchored = false;
}

bool WorldNoticeRockSkeetActive(DWORD now) {
	return g_optWorldRockSkeet && g_worldRockSkeet.until && LONG(g_worldRockSkeet.until - now) > 0;
}

// One fresh, height-qualified Paint sample per slot, keyed to the player userid.
// rideUntil covers the brief window where death clears m_jockeyVictim before the
// kill/feedback consumer reads airborne state.
struct JockeyHeightSample { DWORD at; int uid; float floorZ; DWORD rideUntil; };
static JockeyHeightSample g_jockeyHeightSamples[65]{};
static SRWLOCK g_jockeyHeightLock = SRWLOCK_INIT;
static constexpr DWORD kJockeySampleIntervalMs = 25;
static constexpr DWORD kJockeySampleMaxAgeMs = 60;
static constexpr DWORD kJockeyRideLatchMs = 200;
static constexpr float kJockeyMinHeight = 15.f;

void WorldNoticeClearJockeyHeight(int slot) {
	if (slot <= 0 || slot >= 65) return;
	AcquireSRWLockExclusive(&g_jockeyHeightLock);
	g_jockeyHeightSamples[slot] = {};
	ReleaseSRWLockExclusive(&g_jockeyHeightLock);
}

WorldNoticeState g_worldFfNotice{};
WorldNoticeState g_worldWitchNotice{};
WorldNoticeState g_worldTankNotice{};
WorldNoticeState g_worldRescueNotice{};
// Kill-credit fallback while BossDmg settle picks the top damage contributor.
static int g_worldWitchTrophyFallback = 0;
static int g_worldTankTrophyFallback = 0;
WorldInfectedNoticeState g_worldMeleeSkeetNotice{};
WorldInfectedNoticeState g_worldLevelNotice{};
WorldInfectedNoticeState g_worldSkeetNotice{};
WorldInfectedNoticeState g_worldTongueCutNotice{};
WorldInfectedNoticeState g_worldCrownNotice{};
WorldInfectedNoticeState g_worldTankSlayerNotice{};
int g_worldCrownKind = 0; // 1 melee crown, 2 crown, 3 perfect crown
WorldBileNoticeState g_worldBileNotices[kTeamHudMax]{};
bool g_worldBileAnyActive = false;
WorldNoticeState g_worldWitchStartleNotice[kTeamHudMax]{};
bool g_worldWitchStartleAny = false;
int g_worldControlledBy = 0;
static int g_worldPinKind = 0;
static int g_worldRescueCandidate = 0;
static DWORD g_worldRescueCandidateAt = 0;
static DWORD g_worldControlPollAt = 0;
static DWORD g_worldPinArmedAt = 0;
static DWORD g_worldPinReleaseAt = 0;
static int g_worldRecentController = 0;
static int g_worldRecentPinKind = 0;
static DWORD g_worldControlledRecentUntil = 0;
static int g_worldPendingShoveHelper = 0;
static int g_worldPendingShoveTarget = 0;
static DWORD g_worldPendingShoveAt = 0;
static int g_worldPendingKillVictim = 0;
static int g_worldPendingKillHelper = 0;
static DWORD g_worldPinProbeUntil = 0;
static constexpr DWORD kWorldPinPollMs = 200;
static constexpr DWORD kWorldPinArmMs = 500;
static constexpr DWORD kWorldPinKillWaitMs = 200;
static constexpr DWORD kWorldPinKillGraceMs = 1200;
static constexpr DWORD kWorldPinShoveMs = 3000;
unsigned long g_worldKillFont = 0;
int g_worldKillFontTall = 0;

void WorldNoticeClear() {
	WorldNoticeClearRockSkeet();
	g_worldFfNotice = {};
	g_worldWitchNotice = {};
	g_worldTankNotice = {};
	g_worldRescueNotice = {};
	g_worldMeleeSkeetNotice = {};
	g_worldLevelNotice = {};
	g_worldSkeetNotice = {};
	g_worldTongueCutNotice = {};
	g_worldCrownNotice = {};
	g_worldTankSlayerNotice = {};
	g_worldCrownKind = 0;
	g_worldWitchTrophyFallback = 0;
	g_worldTankTrophyFallback = 0;
	memset(g_worldBileNotices, 0, sizeof(g_worldBileNotices));
	g_worldBileAnyActive = false;
	memset(g_worldWitchStartleNotice, 0, sizeof(g_worldWitchStartleNotice));
	g_worldWitchStartleAny = false;
	WorldNoticeClearPinTrack();
	for (int slot = 1; slot < 65; ++slot) WorldNoticeClearJockeyHeight(slot);
	memset(g_localAirHitAt, 0, sizeof(g_localAirHitAt));
	memset(g_chargerChargeUntil, 0, sizeof(g_chargerChargeUntil));
}

bool WorldNoticeSurvivorEnt(int ent) {
	if (ent <= 0 || ent > 64 || ent == EngLocal()) return false;
	void* e = EntGet(ent);
	if (!EntReadable(e) || g_offTeam < 0 || g_offTeam > 0x4000) return false;
	const int* team = (const int*)((const uint8_t*)e + g_offTeam);
	return PtrCommitted(team) && *team == 2;
}

int WorldNoticeEventPlayer(void* ev, const char* key, const char* fallbackKey) {
	if (!ev || !key) return 0;
	int uid = EvInt(ev, key);
	int ent = uid > 0 ? EngPlayerForUserID(uid) : 0;
	if (ent <= 0 && uid > 0 && uid <= 64) ent = uid;
	if (ent <= 0 && fallbackKey) {
		uid = EvInt(ev, fallbackKey);
		ent = uid > 0 ? EngPlayerForUserID(uid) : 0;
		if (ent <= 0 && uid > 0 && uid <= 64) ent = uid;
	}
	return ent;
}

bool WorldNoticeEventIsLocal(void* ev, const char* key, const char* fallbackKey) {
	const int local = EngLocal();
	return local > 0 && WorldNoticeEventPlayer(ev, key, fallbackKey) == local;
}

// Screen "关键保护" shares the badge. The world marker still draws only when
// g_optWorldRescue is on.
static bool RescueTrackWanted() {
	return g_optWorldRescue || g_optMateSave;
}

void WorldNoticeClearPinTrack() {
	g_worldControlledBy = 0;
	g_worldPinKind = 0;
	g_worldRescueCandidate = 0;
	g_worldRescueCandidateAt = 0;
	g_worldControlPollAt = 0;
	g_worldPinArmedAt = 0;
	g_worldPinReleaseAt = 0;
	g_worldRecentController = 0;
	g_worldRecentPinKind = 0;
	g_worldControlledRecentUntil = 0;
	g_worldPendingShoveHelper = 0;
	g_worldPendingShoveTarget = 0;
	g_worldPendingShoveAt = 0;
	g_worldPendingKillVictim = 0;
	g_worldPendingKillHelper = 0;
	g_worldPinProbeUntil = 0;
}

static bool WorldNoticeReadLocalPin(int* entOut, int* kindOut) {
	const int local = EngLocal();
	void* me = local > 0 ? EntGet(local) : nullptr;
	if (!EntReadable(me)) return false;
	const int offsets[] = { g_offTongueOwner, g_offPounceAttacker, g_offJockeyAttacker,
		g_offCarryAttacker, g_offPummelAttacker };
	const int kinds[] = { kWorldPinTongue, kWorldPinPounce, kWorldPinJockey,
		kWorldPinCharger, kWorldPinCharger };
	for (int i = 0; i < 5; ++i) {
		const int ent = TeamHudReadHandleIdx(me, offsets[i]);
		if (ent > 0 && ent <= 64) {
			if (entOut) *entOut = ent;
			if (kindOut) *kindOut = kinds[i];
			return true;
		}
	}
	return false;
}

static void WorldNoticeRememberPin(int controller, int kind) {
	if (controller <= 0 || controller > 64) return;
	if (controller != g_worldControlledBy) {
		g_worldRescueCandidate = 0;
		g_worldRescueCandidateAt = 0;
		g_worldPinArmedAt = GetTickCount();
	}
	g_worldControlledBy = controller;
	g_worldPinKind = kind;
	g_worldRecentController = controller;
	g_worldRecentPinKind = kind;
	g_worldControlledRecentUntil = GetTickCount() + kWorldPinKillGraceMs;
	g_worldPinReleaseAt = 0;
}

static int WorldNoticeKillController() {
	const DWORD now = GetTickCount();
	if (g_worldControlledBy > 0) return g_worldControlledBy;
	if (g_worldRecentController > 0 && g_worldControlledRecentUntil
		&& now <= g_worldControlledRecentUntil)
		return g_worldRecentController;
	return 0;
}

static bool WorldNoticeShoveCanFree(int kind) {
	return kind == kWorldPinTongue || kind == kWorldPinPounce || kind == kWorldPinJockey;
}

static void WorldNoticeClearPending() {
	g_worldPendingShoveHelper = 0;
	g_worldPendingShoveTarget = 0;
	g_worldPendingShoveAt = 0;
	g_worldPendingKillVictim = 0;
	g_worldPendingKillHelper = 0;
	g_worldPinProbeUntil = 0;
}

static bool WorldNoticeShoveMatches(int kind, int controller, int shoved) {
	if (kind == kWorldPinPounce || kind == kWorldPinJockey)
		return controller > 0 && shoved == controller;
	// Smoker: shove the victim or shove/interrupt the controlling Smoker.
	if (kind == kWorldPinTongue)
		return shoved == EngLocal() || (controller > 0 && shoved == controller);
	return false;
}

static void WorldNoticeAcceptShove(int shoved, int helper, DWORD at) {
	if (helper <= 0 || !at || GetTickCount() - at > kWorldPinShoveMs) return;
	const int kind = g_worldControlledBy > 0 ? g_worldPinKind : g_worldRecentPinKind;
	const int controller = g_worldControlledBy > 0 ? g_worldControlledBy : g_worldRecentController;
	if (!WorldNoticeShoveCanFree(kind)) return;
	if (!WorldNoticeShoveMatches(kind, controller, shoved)) return;
	g_worldRescueCandidate = helper;
	g_worldRescueCandidateAt = at;
}

static void WorldNoticeAskPinProbe() {
	const DWORD until = GetTickCount() + kWorldPinArmMs;
	if (until > g_worldPinProbeUntil) g_worldPinProbeUntil = until;
}

void WorldNoticeOnControlStarted(void* ev, int kind) {
	if (!RescueTrackWanted() || !ev) return;
	if (kind == kWorldPinNone) return;
	if (!WorldNoticeEventIsLocal(ev, "victim", "subject")) return;
	const int controller = WorldNoticeEventPlayer(ev, "userid", "attacker");
	WorldNoticeRememberPin(controller, kind);
	g_worldRescueCandidate = 0;
	g_worldRescueCandidateAt = 0;
	WorldNoticeClearPending();
}

bool WorldNoticeAirborneTrackingWanted() {
	// CS2 kill-feed gold Airshot rows reuse the same verified airborne stamps.
	return g_optWorldMeleeSkeet || g_optWorldSkeet || (g_optElim || SignalEnabled(SigKills)) || g_optKillFx
		|| ChapStatsSpecialTrackWanted()
		|| (g_optKillFeed && g_optKillFeedStyle == 1);
}

bool WorldNoticeChargerTrackingWanted() {
	// CS2 kill-feed Charge Break rows reuse the charge-window tracker.
	return g_optWorldLevel || g_optKillFx || ChapStatsSpecialTrackWanted()
		|| (g_optKillFeed && g_optKillFeedStyle == 1);
}

void WorldNoticeClearUnusedTrackers() {
	if (!WorldNoticeAirborneTrackingWanted())
		memset(g_localAirHitAt, 0, sizeof(g_localAirHitAt));
	if (!WorldNoticeChargerTrackingWanted())
		memset(g_chargerChargeUntil, 0, sizeof(g_chargerChargeUntil));
}

bool WorldNoticeReadAttackLeap(void* ent, int zombieClass) {
	if (!EntReadable(ent) || zombieClass != 3) return false;
	// Hunter's actual flight boolean lives on its replicated CLunge ability.
	// Read the damaged/victim ability on attributed HP drops or death, not a scan.
	if (g_offCustomAbility >= 0 && g_offCustomAbility <= 0x4000) {
		const int* handle = (const int*)((const uint8_t*)ent + g_offCustomAbility);
		if (PtrCommitted(handle)) {
			const int abilityIndex = EntIndexFromHandle(*handle);
			void* ability = abilityIndex > 0 ? EntGet(abilityIndex) : nullptr;
			if (EntReadable(ability) && g_offIsLunging >= 0 && g_offIsLunging <= 0x4000) {
				const unsigned char* active =
					(const unsigned char*)((const uint8_t*)ability + g_offIsLunging);
				if (PtrCommitted(active) && *active != 0) return true;
			}
		}
	}
	// Conservative Hunter-only fallback for client builds where CLunge is not
	// exposed.
	if (g_offIsAttemptingToPounce >= 0
		&& g_offIsAttemptingToPounce <= 0x4000) {
		const unsigned char* active =
			(const unsigned char*)((const uint8_t*)ent + g_offIsAttemptingToPounce);
		return PtrCommitted(active) && *active != 0;
	}
	return false;
}

// Riding a survivor keeps the Jockey off world geometry; that must not count as a skeet.
static bool JockeyIsRidingSurvivor(void* jockey) {
	if (!jockey || g_offJockeyVictim < 0 || g_offJockeyVictim > skmem::kEntFieldMaxOff) return false;
	int handle = 0;
	if (!skmem::Copy(&handle, static_cast<const uint8_t*>(jockey) + g_offJockeyVictim, sizeof(handle)))
		return false;
	return EntIndexFromHandle(handle) > 0;
}

static bool JockeyFootprintClearsGround(const float (&feet)[3], void* jockey, float& floorZ) {
	constexpr float depth = 48.f;
	floorZ = feet[2] - depth;
	// Include nearby support at ledges, and solid props/platforms as well as world geometry.
	constexpr float offsets[][2] = {{0, 0}, {10, 0}, {-10, 0}, {0, 10}, {0, -10}};
	constexpr unsigned groundMask = kContentsSolid | kContentsMoveable | kContentsWindow
		| kContentsMonster | 0x10000u; // CONTENTS_PLAYERCLIP
	for (const auto& offset : offsets) {
		const float start[] = {feet[0] + offset[0], feet[1] + offset[1], feet[2] + 2.f};
		const float end[] = {start[0], start[1], feet[2] - depth};
		TraceResultPod trace{};
		if (!EngTraceLine(start, end, groundMask, jockey, &trace)
			|| trace.startsolid || trace.allsolid
			|| !(trace.fraction >= 0.f && trace.fraction <= 1.f))
			return false;
		const float surfaceZ = start[2] - trace.fraction * (depth + 2.f);
		if (surfaceZ > floorZ) floorZ = surfaceZ;
		if (feet[2] - floorZ < kJockeyMinHeight) return false;
	}
	return true;
}

void WorldNoticeSampleJockeyHeight() {
	if (!g_paintInGame.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
		|| !(WorldNoticeAirborneTrackingWanted() || (g_optParry && (g_optParrySkeet || g_optParryMeleeSkeet))))
		return;
	static DWORD lastSample = 0;
	const DWORD now = GetTickCount();
	if (now - lastSample < kJockeySampleIntervalMs) return;
	lastSample = now;
	const auto validOffset = [](int off) { return off >= 0 && off <= skmem::kEntFieldMaxOff; };
	if (!validOffset(g_offTeam) || !validOffset(g_offZombieClass) || !validOffset(g_offLifeState)
		|| !validOffset(g_offFlags) || !validOffset(g_offOrigin))
		return;
	for (int slot = 1; slot < 65; ++slot) {
		void* entity = EntGet(slot);
		const auto* bytes = static_cast<const uint8_t*>(entity);
		int team = 0, zombieClass = 0, flags = 0;
		unsigned char life = 0;
		if (!entity || !skmem::Copy(&team, bytes + g_offTeam, sizeof(team)) || team != 3
			|| !skmem::Copy(&zombieClass, bytes + g_offZombieClass, sizeof(zombieClass)) || zombieClass != 5
			|| EntNetDormant(slot) || !skmem::Copy(&life, bytes + g_offLifeState, sizeof(life)))
			continue;
		// Death may already have arrived in the entity update; keep the last live
		// sample briefly for the corresponding death event, not for a respawn.
		if (life != 0) continue;
		float feet[3]{};
		if (!skmem::Copy(&flags, bytes + g_offFlags, sizeof(flags)) || (flags & 1)
			|| !skmem::Copy(feet, bytes + g_offOrigin, sizeof(feet))
			|| !std::isfinite(feet[0]) || !std::isfinite(feet[1]) || !std::isfinite(feet[2])) {
			WorldNoticeClearJockeyHeight(slot);
			continue;
		}
		PlayerInfo player{};
		if (!EngPlayerInfo(slot, &player) || player.userid <= 0) {
			WorldNoticeClearJockeyHeight(slot);
			continue;
		}
		// Drop any prior airborne sample while attached; ride kills are not skeets.
		if (JockeyIsRidingSurvivor(entity)) {
			AcquireSRWLockExclusive(&g_jockeyHeightLock);
			g_jockeyHeightSamples[slot] = {0, player.userid, 0.f, now + kJockeyRideLatchMs};
			ReleaseSRWLockExclusive(&g_jockeyHeightLock);
			continue;
		}
		float floorZ = 0.f;
		if (!JockeyFootprintClearsGround(feet, entity, floorZ)) {
			WorldNoticeClearJockeyHeight(slot);
			continue;
		}
		AcquireSRWLockExclusive(&g_jockeyHeightLock);
		g_jockeyHeightSamples[slot] = {now, player.userid, floorZ, 0};
		ReleaseSRWLockExclusive(&g_jockeyHeightLock);
	}
}

bool WorldNoticeJockeyHighEnough(int slot, int uid) {
	if (slot <= 0 || slot >= 65) return false;
	const DWORD now = GetTickCount();
	AcquireSRWLockShared(&g_jockeyHeightLock);
	const JockeyHeightSample sample = g_jockeyHeightSamples[slot];
	ReleaseSRWLockShared(&g_jockeyHeightLock);
	void* entityPtr = EntGet(slot);
	if (JockeyIsRidingSurvivor(entityPtr)) return false;
	if (sample.uid <= 0) return false;
	if (sample.rideUntil && (LONG)(sample.rideUntil - now) > 0) return false;
	if (!sample.at || now - sample.at > kJockeySampleMaxAgeMs) return false;
	// If the entity is still live and has already landed, do not use a sample
	// from the preceding Paint. Post-death flags are not reliable ground evidence.
	const auto* entity = static_cast<const uint8_t*>(entityPtr);
	unsigned char life = 0;
	int flags = 0;
	if (entity && g_offLifeState >= 0 && g_offLifeState <= skmem::kEntFieldMaxOff
		&& g_offFlags >= 0 && g_offFlags <= skmem::kEntFieldMaxOff
		&& skmem::Copy(&life, entity + g_offLifeState, sizeof(life)) && life == 0
		&& skmem::Copy(&flags, entity + g_offFlags, sizeof(flags)) && (flags & 1))
		return false;
	// A descending Jockey may have crossed the threshold since the last Paint.
	float feet[3]{};
	if (entity && g_offOrigin >= 0 && g_offOrigin <= skmem::kEntFieldMaxOff
		&& skmem::Copy(feet, entity + g_offOrigin, sizeof(feet)) && std::isfinite(feet[2])
		&& feet[2] - sample.floorZ < kJockeyMinHeight)
		return false;
	if (uid <= 0) {
		PlayerInfo player{};
		if (!EngPlayerInfo(slot, &player)) return false;
		uid = player.userid;
	}
	return uid == sample.uid;
}

// Called on Paint after HP attribution; only the damaged slot and its ability
// are read. No dependence on the unavailable client hurt events.
void WorldNoticeTrackAirborneEntity(void* e, int victim) {
	if (!WorldNoticeAirborneTrackingWanted()) return;
	if (victim <= 0 || victim >= 65 || g_offFlags < 0 || g_offFlags > 0x4000) return;
	if (!EntReadable(e)) return;
	int zombieClass = 0;
	if (g_offZombieClass >= 0 && g_offZombieClass <= 0x4000) {
		const int* zc = (const int*)((const uint8_t*)e + g_offZombieClass);
		if (!PtrCommitted(zc) || *zc != 3) return; // Hunter only; Jockey uses the height sample.
		zombieClass = *zc;
	}
	const int* flags = (const int*)((const uint8_t*)e + g_offFlags);
	if (!PtrCommitted(flags)) return;
	const bool attackAirborne = ((*flags & 1) == 0) && WorldNoticeReadAttackLeap(e, zombieClass);
	g_localAirHitAt[victim] = attackAirborne ? GetTickCount() : 0;
}


void WorldNoticeOnChargerCharge(void* ev, bool started) {
	if (!SkeetoFeaturesOn() || !ev) return;
	const int charger = WorldNoticeEventPlayer(ev, "userid", "attacker");
	if (charger <= 0 || charger >= 65) return;
	const DWORD now = GetTickCount();
	// charge_end can precede player_death in the same attack; retain a tiny grace window.
	g_chargerChargeUntil[charger] = started ? now + 8000u : now + 450u;
}

bool WorldNoticeChargeWindow(int ent) {
	return ent > 0 && ent < 65 && g_chargerChargeUntil[ent]
		&& GetTickCount() <= g_chargerChargeUntil[ent];
}

bool WorldNoticeWasCharging(int ent) {
	return WorldNoticeChargerTrackingWanted() && WorldNoticeChargeWindow(ent);
}

void WorldNoticeTriggerRescue(int helper) {
	if (!RescueTrackWanted() || !WorldNoticeSurvivorEnt(helper)) return;
	if (g_optMateSave)
		MateAlertOnRescue(helper);
	if (!g_optWorldRescue) return;
	const DWORD now = SkeetoAnimationMs();
	g_worldRescueNotice.ent = helper;
	g_worldRescueNotice.born = now;
	g_worldRescueNotice.until = now + 2000u;
}

void WorldNoticeRescuePump() {
	WorldNoticeControlTick();
}

static void WorldNoticeBeginReleaseWait() {
	if (g_worldPinReleaseAt) return;
	if (g_worldControlledBy > 0) {
		g_worldRecentController = g_worldControlledBy;
		g_worldRecentPinKind = g_worldPinKind;
		g_worldControlledRecentUntil = GetTickCount() + kWorldPinKillGraceMs;
	}
	g_worldControlledBy = 0;
	g_worldPinKind = 0;
	g_worldPinArmedAt = 0;
	g_worldPinReleaseAt = GetTickCount();
	g_worldControlPollAt = g_worldPinReleaseAt;
}

static void WorldNoticeFinishShoveCandidate() {
	const int kind = g_worldRecentPinKind;
	const int helper = g_worldRescueCandidate;
	const DWORD marked = g_worldRescueCandidateAt;
	g_worldPinReleaseAt = 0;
	g_worldRescueCandidate = 0;
	g_worldRescueCandidateAt = 0;
	g_worldControlledBy = 0;
	g_worldPinKind = 0;
	if (!WorldNoticeShoveCanFree(kind) || helper <= 0 || !marked) return;
	if (GetTickCount() - marked > kWorldPinShoveMs) return;
	WorldNoticeTriggerRescue(helper);
}

void WorldNoticeControlTick() {
	if (!RescueTrackWanted()) {
		WorldNoticeClearPinTrack();
		return;
	}
	const DWORD now = GetTickCount();
	const bool probing = g_worldPinProbeUntil && now <= g_worldPinProbeUntil;
	if (g_worldControlledBy <= 0 && !g_worldPinReleaseAt && !probing) {
		if (g_worldPendingShoveHelper || g_worldPendingKillVictim) WorldNoticeClearPending();
		return;
	}
	if (g_worldControlPollAt && now - g_worldControlPollAt < kWorldPinPollMs) return;
	g_worldControlPollAt = now;
	if (g_worldPinReleaseAt) {
		if (now - g_worldPinReleaseAt >= kWorldPinKillWaitMs)
			WorldNoticeFinishShoveCandidate();
		return;
	}
	int ent = 0, kind = 0;
	if (WorldNoticeReadLocalPin(&ent, &kind)) {
		if (ent != g_worldControlledBy)
			WorldNoticeRememberPin(ent, kind);
		else {
			g_worldRecentController = ent;
			g_worldControlledRecentUntil = now + kWorldPinKillGraceMs;
		}
		if (g_worldPendingKillVictim == ent && WorldNoticeSurvivorEnt(g_worldPendingKillHelper)) {
			const int helper = g_worldPendingKillHelper;
			WorldNoticeClearPending();
			g_worldRescueCandidate = 0;
			g_worldRescueCandidateAt = 0;
			g_worldPinReleaseAt = 0;
			g_worldControlledBy = 0;
			g_worldPinKind = 0;
			g_worldControlledRecentUntil = 0;
			WorldNoticeTriggerRescue(helper);
			return;
		}
		if (g_worldPendingShoveHelper)
			WorldNoticeAcceptShove(g_worldPendingShoveTarget, g_worldPendingShoveHelper,
				g_worldPendingShoveAt);
		WorldNoticeClearPending();
		return;
	}
	if (g_worldControlledBy <= 0) {
		if (!probing) WorldNoticeClearPending();
		return;
	}
	if (g_worldPinArmedAt && now - g_worldPinArmedAt < kWorldPinArmMs) return;
	WorldNoticeBeginReleaseWait();
}

void WorldNoticeOnPinShove(void* ev) {
	if (!RescueTrackWanted() || !ev) return;
	int shoved = WorldNoticeEventPlayer(ev, "userid", "entityid");
	int helper = WorldNoticeEventPlayer(ev, "attacker", "attackerentid");
	if (!WorldNoticeSurvivorEnt(helper) && WorldNoticeSurvivorEnt(shoved)) {
		const int swap = shoved;
		shoved = helper;
		helper = swap;
	}
	if (!WorldNoticeSurvivorEnt(helper)) return;
	const DWORD now = GetTickCount();
	const int kind = g_worldControlledBy > 0 ? g_worldPinKind
		: ((g_worldPinReleaseAt || (g_worldControlledRecentUntil && now <= g_worldControlledRecentUntil))
			? g_worldRecentPinKind : 0);
	if (kind != 0) {
		WorldNoticeAcceptShove(shoved, helper, now);
		return;
	}
	g_worldPendingShoveHelper = helper;
	g_worldPendingShoveTarget = shoved;
	g_worldPendingShoveAt = now;
	WorldNoticeAskPinProbe();
}

void WorldNoticeOnPinKill(void* ev) {
	if (!RescueTrackWanted() || !ev) return;
	const char* name = EvStr(ev, "victimname");
	const bool pinnedSi = name && (!strcmp(name, "Smoker") || !strcmp(name, "Hunter")
		|| !strcmp(name, "Jockey") || !strcmp(name, "Charger"));
	if (!pinnedSi) return;
	const int victim = WorldNoticeEventPlayer(ev, "userid", "entityid");
	const int helper = WorldNoticeEventPlayer(ev, "attacker", "attackerentid");
	if (victim <= 0 || !WorldNoticeSurvivorEnt(helper)) return;
	const int controller = WorldNoticeKillController();
	if (controller <= 0) {
		g_worldPendingKillVictim = victim;
		g_worldPendingKillHelper = helper;
		WorldNoticeAskPinProbe();
		return;
	}
	if (victim != controller) return;
	WorldNoticeClearPending();
	g_worldRescueCandidate = 0;
	g_worldRescueCandidateAt = 0;
	g_worldPinReleaseAt = 0;
	g_worldControlledBy = 0;
	g_worldPinKind = 0;
	g_worldControlledRecentUntil = 0;
	WorldNoticeTriggerRescue(helper);
}

void WorldNoticeOnPinEnd(void* ev, const char* whoKey) {
	if (!RescueTrackWanted() || !ev) return;
	const int victimId = EvInt(ev, "victim", 0);
	const bool localVictim = WorldNoticeEventIsLocal(ev, "victim", "subject");
	const int eventController = WorldNoticeEventPlayer(ev, "userid", "attacker");
	if (victimId > 0 && !localVictim) return;
	if (!localVictim && (g_worldControlledBy <= 0 || eventController != g_worldControlledBy)
		&& (g_worldRecentController <= 0 || eventController != g_worldRecentController))
		return;
	if (whoKey && whoKey[0] && localVictim) {
		const int who = EvInt(ev, whoKey, 0);
		if (who > 0 && who != victimId) {
			WorldNoticeClearPending();
			g_worldRescueCandidate = 0;
			g_worldRescueCandidateAt = 0;
			g_worldPinReleaseAt = 0;
			g_worldControlledBy = 0;
			g_worldPinKind = 0;
			g_worldControlledRecentUntil = 0;
			WorldNoticeTriggerRescue(WorldNoticeEventPlayer(ev, whoKey));
			return;
		}
	}
	WorldNoticeBeginReleaseWait();
}

void WorldNoticeOnReviveSuccess(void* ev) {
	if (!RescueTrackWanted() || !ev || !WorldNoticeEventIsLocal(ev, "subject")) return;
	WorldNoticeTriggerRescue(WorldNoticeEventPlayer(ev, "userid"));
}

void WorldNoticeOnDefibSuccess(void* ev) {
	if (!RescueTrackWanted() || !ev || !WorldNoticeEventIsLocal(ev, "subject")) return;
	WorldNoticeTriggerRescue(WorldNoticeEventPlayer(ev, "userid"));
}

// Event-only: player_now_it / player_no_longer_it. No idle remapping —
// that path caused false triggers and stuck markers worse than idle hide.
void WorldNoticeOnBile(void* ev, bool active) {
	if (!g_optWorldBileMark || !ev) return;
	const int ent = WorldNoticeEventPlayer(ev, "userid", "subject");
	if (!WorldNoticeSurvivorEnt(ent)) return;
	if (!active) {
		for (int i = 0; i < kTeamHudMax; ++i)
			if (g_worldBileNotices[i].ent == ent) g_worldBileNotices[i] = {};
		g_worldBileAnyActive = false;
		for (int i = 0; i < kTeamHudMax; ++i)
			if (g_worldBileNotices[i].ent) { g_worldBileAnyActive = true; break; }
		return;
	}
	int freeSlot = -1;
	for (int i = 0; i < kTeamHudMax; ++i) {
		if (g_worldBileNotices[i].ent == ent) { freeSlot = i; break; }
		if (freeSlot < 0 && g_worldBileNotices[i].ent == 0) freeSlot = i;
	}
	if (freeSlot < 0) freeSlot = 0;
	g_worldBileNotices[freeSlot].ent = ent;
	g_worldBileNotices[freeSlot].born = SkeetoAnimationMs();
	g_worldBileAnyActive = true;
}

bool WorldNoticeSnapshotInfected(WorldInfectedNoticeState* out, int ent, float eventX, float eventY, float eventZ) {
	if (!out) return false;
	float x = eventX, y = eventY, z = eventZ;
	void* e = ent > 0 ? EntGet(ent) : nullptr;
	if ((x == 0.f && y == 0.f && z == 0.f) && EntReadable(e)
		&& g_offOrigin >= 0 && g_offOrigin <= 0x4000) {
		const float* o = (const float*)((const uint8_t*)e + g_offOrigin);
		if (PtrCommitted(o)) { x = o[0]; y = o[1]; z = o[2]; }
	}
	if (x == 0.f && y == 0.f && z == 0.f) return false;
	int zc = 0;
	if (EntReadable(e) && g_offZombieClass >= 0 && g_offZombieClass <= 0x4000) {
		const int* pz = (const int*)((const uint8_t*)e + g_offZombieClass);
		if (PtrCommitted(pz)) zc = *pz;
	}
	out->world[0] = x;
	out->world[1] = y;
	out->world[2] = z + LocalPlayHeadLift(zc) + 12.f;
	const DWORD now = SkeetoAnimationMs();
	out->born = now;
	out->until = now + 2000u;
	return true;
}

void WorldNoticeOnWitchKilled(void* ev) {
	if (!g_optWorldWitchKill || !ev) return;
	int killerUid = EvInt(ev, "userid");
	if (killerUid <= 0) killerUid = EvInt(ev, "attacker");
	const int killer = killerUid > 0 ? EngPlayerForUserID(killerUid) : 0;
	g_worldWitchTrophyFallback = WorldNoticeSurvivorEnt(killer) ? killer : 0;
	// Arm after the same settle window as BossDmgBoard (top damage, not kill credit).
	BossDmgBoardOnWitchKilled();
}

void WorldNoticeOnTankKilled(void* ev) {
	if (!g_optWorldTankKill || !ev) return;
	const char* victim = EvStr(ev, "victimname");
	if (!victim || _stricmp(victim, "Tank")) return;
	int killerUid = EvInt(ev, "attacker");
	if (killerUid <= 0) killerUid = EvInt(ev, "userid");
	const int killer = killerUid > 0 ? EngPlayerForUserID(killerUid) : 0;
	g_worldTankTrophyFallback = WorldNoticeSurvivorEnt(killer) ? killer : 0;
	BossDmgBoardOnTankKilled();
}

void WorldNoticeOnTankSlayer(void* ev) {
	if (!g_optWorldTankSlayer || !ev || !IsLocalAttacker(ev)) return;
	const char* victim = EvStr(ev, "victimname");
	if (!victim || _stricmp(victim, "Tank")) return;
	const int ent = WorldNoticeEventPlayer(ev, "userid", "entityid");
	if (WorldNoticeSnapshotInfected(&g_worldTankSlayerNotice, ent,
		EvFloat(ev, "victim_x"), EvFloat(ev, "victim_y"), EvFloat(ev, "victim_z"))) {
		// SnapshotInfected already applies Tank's head-height anchor. Lower this
		// large badge to the upper torso instead of placing it above the model.
		g_worldTankSlayerNotice.world[2] -= 18.f;
		g_worldTankSlayerNotice.until = g_worldTankSlayerNotice.born + 2600u;
	}
}

bool WorldNoticeHeadScreen(int ent, float* sx, float* sy, int sw, int sh) {
	if (!sx || !sy || !WorldNoticeSurvivorEnt(ent)) return false;
	void* e = EntGet(ent);
	if (!e || g_offOrigin < 0 || g_offOrigin > 0x4000) return false;
	const float* o = (const float*)((const uint8_t*)e + g_offOrigin);
	if (!PtrCommitted(o)) return false;
	float world[3] = { o[0], o[1], o[2] };
	float lift = 70.f;
	if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000) {
		const float* vo = (const float*)((const uint8_t*)e + g_offViewOffset);
		if (PtrCommitted(vo) && vo[2] > 16.f && vo[2] < 120.f)
			lift = vo[2] + 9.f;
	}
	world[2] += lift;
	return LocalPlayWorldToScreen(world, sx, sy, sw, sh);
}

void WorldNoticeDrawTrophy(int cx, int cy, int alpha, const wchar_t* text) {
	// Tiny trophy silhouette: two handles, tapered cup, stem and base.
	SurfColor(0, 0, 0, alpha * 2 / 3);
	SurfFill(cx - 15, cy - 13, cx + 16, cy - 8);
	SurfFill(cx - 12, cy - 10, cx + 13, cy + 7);
	SurfFill(cx - 3, cy + 6, cx + 4, cy + 16);
	SurfFill(cx - 10, cy + 15, cx + 11, cy + 20);
	SurfColor(255, 188, 46, alpha);
	SurfFill(cx - 12, cy - 12, cx + 13, cy - 9);
	for (int r = 0; r < 12; ++r) {
		const int inset = r / 4;
		SurfFill(cx - 10 + inset, cy - 9 + r, cx + 11 - inset, cy - 8 + r);
	}
	SurfLine(cx - 10, cy - 8, cx - 17, cy - 8);
	SurfLine(cx - 17, cy - 8, cx - 14, cy + 2);
	SurfLine(cx - 14, cy + 2, cx - 7, cy + 4);
	SurfLine(cx + 10, cy - 8, cx + 17, cy - 8);
	SurfLine(cx + 17, cy - 8, cx + 14, cy + 2);
	SurfLine(cx + 14, cy + 2, cx + 7, cy + 4);
	SurfFill(cx - 2, cy + 3, cx + 3, cy + 15);
	SurfFill(cx - 9, cy + 14, cx + 10, cy + 18);
	SurfColor(255, 236, 145, alpha * 3 / 4);
	SurfLine(cx - 8, cy - 9, cx + 8, cy - 9);
	if (g_teamWorldFont) {
		const int tw = SurfTextWFont(g_teamWorldFont, text);
		SurfTextAt(g_teamWorldFont, cx - tw / 2, cy + 20, RGB(255, 210, 92), text);
	}
}

void WorldNoticeDrawRescue(int cx, int cy, int alpha) {
	// Cyan shield + medical cross, deliberately compact and texture-free.
	SurfColor(8, 20, 24, alpha * 3 / 4);
	SurfFill(cx - 17, cy - 15, cx + 18, cy + 9);
	SurfColor(92, 232, 238, alpha);
	SurfLine(cx - 16, cy - 14, cx + 16, cy - 14);
	SurfLine(cx - 16, cy - 14, cx - 13, cy + 8);
	SurfLine(cx + 16, cy - 14, cx + 13, cy + 8);
	SurfLine(cx - 13, cy + 8, cx, cy + 18);
	SurfLine(cx + 13, cy + 8, cx, cy + 18);
	SurfFill(cx - 3, cy - 10, cx + 4, cy + 11);
	SurfFill(cx - 10, cy - 3, cx + 11, cy + 4);
}

static void WorldNoticeDrawFriendlyFire(int cx, int cy, int alpha) {
	// Restored original compact warning diamond; primitive-only, no material allocation.
	SurfColor(0, 0, 0, alpha * 3 / 4);
	for (int d = 0; d < 3; ++d) {
		SurfLine(cx, cy - 18 - d, cx + 18 + d, cy);
		SurfLine(cx + 18 + d, cy, cx, cy + 18 + d);
		SurfLine(cx, cy + 18 + d, cx - 18 - d, cy);
		SurfLine(cx - 18 - d, cy, cx, cy - 18 - d);
	}
	SurfColor(255, 54, 46, alpha);
	SurfLine(cx, cy - 17, cx + 17, cy);
	SurfLine(cx + 17, cy, cx, cy + 17);
	SurfLine(cx, cy + 17, cx - 17, cy);
	SurfLine(cx - 17, cy, cx, cy - 17);
	SurfFill(cx - 2, cy - 10, cx + 3, cy + 5);
	SurfFill(cx - 2, cy + 9, cx + 3, cy + 14);
	if (g_teamWorldFont) {
		const wchar_t* text = UiText(UiId::WorldFriendlyFireLabel, L"友伤");
		const int tw = SurfTextWFont(g_teamWorldFont, text);
		SurfTextAt(g_teamWorldFont, cx - tw / 2, cy + 20, RGB(255, 105, 92), text);
	}
}

void WorldNoticeThickLine(int x0, int y0, int x1, int y1, int thick,
	int r, int g, int b, int alpha) {
	if (thick < 1) thick = 1;
	SurfColor(r, g, b, alpha);
	const bool wide = abs(x1 - x0) >= abs(y1 - y0);
	const int half = thick / 2;
	for (int d = -half; d <= half; ++d) {
		if (wide) SurfLine(x0, y0 + d, x1, y1 + d);
		else SurfLine(x0 + d, y0, x1 + d, y1);
	}
}

void WorldNoticeDrawTechDiamond(int cx, int cy, int radius, int r, int g, int b, int alpha) {
	// Dense dark core isolates the emblem from bright maps; broken outer rails add motion.
	SurfColor(3, 8, 13, alpha * 4 / 5);
	for (int y = -radius + 7; y <= radius - 7; ++y) {
		const int span = radius - 7 - abs(y);
		SurfFill(cx - span, cy + y, cx + span + 1, cy + y + 1);
	}
	for (int d = 0; d < 3; ++d) {
		SurfColor(r, g, b, alpha * (3 - d) / 3);
		const int rr = radius - d * 2;
		SurfLine(cx, cy - rr, cx + rr, cy);
		SurfLine(cx + rr, cy, cx, cy + rr);
		SurfLine(cx, cy + rr, cx - rr, cy);
		SurfLine(cx - rr, cy, cx, cy - rr);
	}
	SurfColor(r, g, b, alpha / 2);
	SurfLine(cx - radius - 8, cy - 8, cx - radius - 2, cy - 2);
	SurfLine(cx + radius + 8, cy + 8, cx + radius + 2, cy + 2);
	SurfLine(cx - 8, cy + radius + 8, cx - 2, cy + radius + 2);
	SurfLine(cx + 8, cy - radius - 8, cx + 2, cy - radius - 2);
}

int WorldNoticeKillPx(int v) {
	if (v == 0) return 0;
	const int mag = HudScalePx(v < 0 ? -v : v, 140);
	return v < 0 ? -mag : mag;
}

bool WorldNoticeProjectCloseKill(const float* world, float* sx, float* sy, int sw, int sh) {
	if (!world || !sx || !sy) return false;
	if (!LocalPlayWorldToScreen(world, sx, sy, sw, sh)) {
		// At melee distance the victim anchor can cross the camera near plane. Keep
		// this short-lived local achievement visible near the upper crosshair only
		// when the stored world point is genuinely close; far off-screen targets
		// remain hidden like ordinary world HUD elements.
		float eye[3]{};
		if (!LocalEyePos(eye)) return false;
		const float dx = world[0] - eye[0];
		const float dy = world[1] - eye[1];
		const float dz = world[2] - eye[2];
		if (dx * dx + dy * dy + dz * dz > 180.f * 180.f) return false;
		*sx = sw * 0.5f;
		*sy = sh * 0.40f;
	}
	const int marginX = WorldNoticeKillPx(48);
	const int marginTop = WorldNoticeKillPx(52);
	const int marginBottom = WorldNoticeKillPx(64);
	if (*sx < marginX) *sx = (float)marginX;
	if (*sx > sw - marginX) *sx = (float)(sw - marginX);
	if (*sy < marginTop) *sy = (float)marginTop;
	if (*sy > sh - marginBottom) *sy = (float)(sh - marginBottom);
	return true;
}

static bool WorldNoticeTryDrawBadge(WorldNoticeBadge badge, const char* material, int cx, int cy, int radius, int alpha) {
	if (!(g_worldNoticeTextureStyles & WorldNoticeBadgeBit(badge))) return false;
	const int id = SurfHudMat(material);
	int w = 0, h = 0;
	// Missing or error materials keep the existing notice visible without the asset pack.
	if (!SurfHudMatSize(id, &w, &h) || w != h || w < 64) return false;
	SurfColor(255, 255, 255, alpha);
	return SurfDrawTexturedUv(cx - radius, cy - radius, cx + radius, cy + radius,
		id, 0.f, 0.f, 1.f, 1.f);
}

void WorldNoticeDrawRockSkeet(int cx, int cy, int alpha) {
	auto p = [](int v) { return WorldNoticeKillPx(v); };
	if (!WorldNoticeTryDrawBadge(WorldNoticeBadge::RockSkeet, "skeeto/world_notice/rock_skeet", cx, cy, p(34), alpha)) {
		// Two offset stone silhouettes, separated by a diagonal fissure.
		constexpr int left[][2] = {{-25, 9}, {-27, -4}, {-18, -18}, {-5, -24},
			{13, -20}, {7, -11}, {9, -3}, {-4, 2}, {-8, 12}, {-16, 17}, {-25, 9}};
		constexpr int right[][2] = {{-11, 23}, {-4, 17}, {0, 8}, {16, 1},
			{14, -6}, {22, -11}, {29, 0}, {27, 15}, {14, 24}, {2, 27}, {-11, 23}};
		auto edge = [&](int x0, int y0, int x1, int y1, int r, int g, int b, int width) {
			WorldNoticeThickLine(cx+p(x0), cy+p(y0), cx+p(x1), cy+p(y1), p(width), r, g, b, alpha);
		};
		auto contour = [&](const auto& shape) {
			for (int i = 1; i < _countof(shape); ++i)
				edge(shape[i-1][0], shape[i-1][1], shape[i][0], shape[i][1], 22, 21, 24, 5);
			for (int i = 1; i < _countof(shape); ++i)
				edge(shape[i-1][0], shape[i-1][1], shape[i][0], shape[i][1], 130, 124, 126, 2);
		};
		contour(left);
		contour(right);
		edge(7, -11, 9, -3, 255, 241, 196, 3);
		edge(9, -3, -4, 2, 255, 241, 196, 3);
		edge(-4, 2, -8, 12, 255, 241, 196, 3);
		edge(0, 8, 16, 1, 255, 238, 175, 3);
		edge(18, -21, 23, -28, 255, 174, 49, 4);
		edge(25, -17, 31, -20, 255, 191, 64, 3);
		edge(-16, 23, -22, 30, 255, 174, 49, 4);
	}
	if (g_worldKillFont) {
		const wchar_t* text = L"rock skeet";
		const int tw = SurfTextWFont(g_worldKillFont, text);
		SurfTextAt(g_worldKillFont, cx - tw / 2, cy + p(34), RGB(255, 184, 63), text);
	}
}

void WorldNoticeDrawMeleeSkeet(int cx, int cy, int alpha) {
	auto p = [](int v) { return WorldNoticeKillPx(v); };
	if (!WorldNoticeTryDrawBadge(WorldNoticeBadge::MeleeSkeet, "skeeto/world_notice/melee_skeet", cx, cy, p(34), alpha)) {
		WorldNoticeDrawTechDiamond(cx, cy, p(29), 42, 178, 255, alpha);
		// Ice wings / impact shards.
		WorldNoticeThickLine(cx + p(-25), cy + p(8), cx + p(-9), cy + p(-5), p(3), 48, 185, 255, alpha);
		WorldNoticeThickLine(cx + p(-23), cy + p(16), cx + p(-8), cy + p(3), p(2), 86, 221, 255, alpha);
		WorldNoticeThickLine(cx + p(25), cy + p(8), cx + p(9), cy + p(-5), p(3), 48, 185, 255, alpha);
		WorldNoticeThickLine(cx + p(23), cy + p(16), cx + p(8), cy + p(3), p(2), 86, 221, 255, alpha);
		// Large diagonal blade with dark shadow, bright spine and guard.
		WorldNoticeThickLine(cx + p(-10), cy + p(21), cx + p(11), cy + p(-22), p(8), 0, 10, 18, alpha);
		WorldNoticeThickLine(cx + p(-8), cy + p(18), cx + p(12), cy + p(-23), p(5), 214, 244, 255, alpha);
		WorldNoticeThickLine(cx + p(-5), cy + p(15), cx + p(11), cy + p(-19), p(2), 255, 255, 255, alpha);
		WorldNoticeThickLine(cx + p(-14), cy + p(12), cx + p(4), cy + p(20), p(5), 22, 104, 170, alpha);
		SurfColor(100, 220, 255, alpha);
		SurfFill(cx + p(-10), cy + p(19), cx + p(-4), cy + p(27));
	}
	if (g_worldKillFont) {
		const wchar_t* text = L"MELEE";
		const int tw = SurfTextWFont(g_worldKillFont, text);
		SurfTextAt(g_worldKillFont, cx - tw / 2, cy + p(33), RGB(118, 220, 255), text);
	}
}

void WorldNoticeDrawLevel(int cx, int cy, int alpha) {
	auto p = [](int v) { return WorldNoticeKillPx(v); };
	if (!WorldNoticeTryDrawBadge(WorldNoticeBadge::Level, "skeeto/world_notice/level", cx, cy, p(34), alpha)) {
		WorldNoticeDrawTechDiamond(cx, cy, p(30), 255, 116, 22, alpha);
		// Twin forward chevrons make the charging direction readable at a glance.
		WorldNoticeThickLine(cx + p(-25), cy + p(-16), cx + p(-7), cy, p(6), 116, 40, 4, alpha);
		WorldNoticeThickLine(cx + p(-7), cy, cx + p(-25), cy + p(16), p(6), 230, 72, 8, alpha);
		WorldNoticeThickLine(cx + p(2), cy + p(-16), cx + p(20), cy, p(6), 180, 52, 4, alpha);
		WorldNoticeThickLine(cx + p(20), cy, cx + p(2), cy + p(16), p(6), 255, 130, 24, alpha);
		// Heavy knife cutting against the direction of travel.
		WorldNoticeThickLine(cx + p(-14), cy + p(22), cx + p(13), cy + p(-22), p(9), 12, 6, 2, alpha);
		WorldNoticeThickLine(cx + p(-11), cy + p(19), cx + p(15), cy + p(-23), p(5), 255, 225, 182, alpha);
		WorldNoticeThickLine(cx + p(-7), cy + p(15), cx + p(13), cy + p(-18), p(2), 255, 255, 238, alpha);
		WorldNoticeThickLine(cx + p(-18), cy + p(12), cx + p(2), cy + p(23), p(5), 122, 48, 8, alpha);
		SurfColor(255, 171, 54, alpha);
		SurfFill(cx + p(-14), cy + p(20), cx + p(-7), cy + p(29));
	}
	if (g_worldKillFont) {
		const wchar_t* text = L"LEVEL";
		const int tw = SurfTextWFont(g_worldKillFont, text);
		SurfTextAt(g_worldKillFont, cx - tw / 2, cy + p(34), RGB(255, 166, 66), text);
	}
}

void WorldNoticeDrawSkeet(int cx, int cy, int alpha) {
	if (!WorldNoticeTryDrawBadge(WorldNoticeBadge::Skeet, "skeeto/world_notice/skeet", cx, cy, WorldNoticeKillPx(33), alpha)) {
		WorldNoticeDrawTechDiamond(cx, cy, 29, 255, 48, 42, alpha);
		// Ballistic seal: concentric broken rails + white-hot tracer into a dark impact core.
		SurfColor(255, 70, 58, alpha);
		for (int d = 0; d < 2; ++d) {
			const int r = 21 - d * 4;
			SurfLine(cx - r, cy - 7, cx - 12, cy - r);
			SurfLine(cx + 7, cy - r, cx + r, cy - 10);
			SurfLine(cx + r, cy + 7, cx + 11, cy + r);
			SurfLine(cx - 7, cy + r, cx - r, cy + 10);
		}
		WorldNoticeThickLine(cx - 25, cy + 18, cx + 17, cy - 14, 7, 18, 2, 2, alpha);
		WorldNoticeThickLine(cx - 23, cy + 16, cx + 18, cy - 15, 4, 255, 88, 68, alpha);
		WorldNoticeThickLine(cx - 19, cy + 13, cx + 16, cy - 13, 1, 255, 246, 224, alpha);
		// Impact crack, deliberately asymmetric so it reads as a shot rather than a generic star.
		WorldNoticeThickLine(cx, cy, cx - 4, cy - 23, 3, 255, 58, 48, alpha);
		WorldNoticeThickLine(cx, cy, cx + 23, cy + 4, 3, 255, 58, 48, alpha);
		WorldNoticeThickLine(cx, cy, cx + 9, cy + 22, 2, 255, 120, 80, alpha);
		WorldNoticeThickLine(cx, cy, cx - 21, cy - 5, 2, 255, 120, 80, alpha);
		SurfColor(2, 2, 3, alpha);
		SurfFill(cx - 6, cy - 6, cx + 7, cy + 7);
		SurfColor(255, 218, 186, alpha);
		SurfOutline(cx - 7, cy - 7, cx + 8, cy + 8);
	}
	if (g_teamWorldFont) {
		const wchar_t* text = L"SKEET";
		const int tw = SurfTextWFont(g_teamWorldFont, text);
		SurfTextAt(g_teamWorldFont, cx - tw / 2, cy + 33, RGB(255, 106, 84), text);
	}
}

void WorldNoticeDrawTongueCut(int cx, int cy, int alpha) {
	if (!WorldNoticeTryDrawBadge(WorldNoticeBadge::TongueCut, "skeeto/world_notice/tongue_cut", cx, cy, WorldNoticeKillPx(28), alpha)) {
		WorldNoticeDrawTechDiamond(cx, cy, 23, 156, 236, 32, alpha);
		// Two severed tongue segments, curled away from a bright cutting slash.
		WorldNoticeThickLine(cx - 18, cy - 6, cx - 9, cy - 10, 6, 62, 90, 18, alpha);
		WorldNoticeThickLine(cx - 10, cy - 10, cx - 3, cy - 4, 5, 128, 190, 30, alpha);
		WorldNoticeThickLine(cx + 4, cy + 5, cx + 10, cy + 11, 5, 128, 190, 30, alpha);
		WorldNoticeThickLine(cx + 10, cy + 11, cx + 18, cy + 6, 6, 62, 90, 18, alpha);
		SurfColor(220, 255, 92, alpha);
		SurfFill(cx - 5, cy - 7, cx - 2, cy - 4);
		SurfFill(cx + 2, cy + 2, cx + 6, cy + 6);
		// Neon sever line and two small fragments.
		WorldNoticeThickLine(cx - 18, cy + 18, cx + 18, cy - 18, 6, 4, 12, 2, alpha);
		WorldNoticeThickLine(cx - 17, cy + 17, cx + 17, cy - 17, 3, 202, 255, 62, alpha);
		WorldNoticeThickLine(cx - 14, cy + 14, cx + 15, cy - 15, 1, 248, 255, 190, alpha);
		SurfColor(174, 248, 42, alpha);
		SurfFill(cx - 21, cy + 4, cx - 17, cy + 8);
		SurfFill(cx + 17, cy - 9, cx + 22, cy - 5);
	}
	if (g_teamWorldFont) {
		const wchar_t* text = L"CUT";
		const int tw = SurfTextWFont(g_teamWorldFont, text);
		SurfTextAt(g_teamWorldFont, cx - tw / 2, cy + 27, RGB(180, 245, 58), text);
	}
}

void WorldNoticeDrawCrown(int cx, int cy, int alpha, int kind) {
	auto p = [](int v) { return WorldNoticeKillPx(v); };
	const bool melee = kind == 1;
	const bool perfect = kind == 3;
	const int r = melee ? 72 : 255;
	const int g = melee ? 205 : (perfect ? 92 : 190);
	const int b = melee ? 255 : (perfect ? 210 : 38);
	const char* material = melee ? "skeeto/world_notice/melee_crown"
		: perfect ? "skeeto/world_notice/perfect_crown" : "skeeto/world_notice/crown";
	const auto badge = melee ? WorldNoticeBadge::MeleeCrown
		: perfect ? WorldNoticeBadge::PerfectCrown : WorldNoticeBadge::Crown;
	const bool textured = WorldNoticeTryDrawBadge(badge, material, cx, cy, p(perfect ? 36 : 33), alpha);
	if (!textured) {
		WorldNoticeDrawTechDiamond(cx, cy, p(perfect ? 31 : 27), r, g, b, alpha);
		// Wide crown silhouette with three readable spikes and a bright lower rail.
		SurfColor(0, 0, 0, alpha * 3 / 4);
		SurfFill(cx + p(-25), cy + p(4), cx + p(26), cy + p(17));
		WorldNoticeThickLine(cx + p(-24), cy + p(5), cx + p(-20), cy + p(-17), p(7), 0, 0, 0, alpha);
		WorldNoticeThickLine(cx + p(-5), cy + p(5), cx, cy + p(-25), p(8), 0, 0, 0, alpha);
		WorldNoticeThickLine(cx + p(20), cy + p(5), cx + p(24), cy + p(-17), p(7), 0, 0, 0, alpha);
		SurfColor(r, g, b, alpha);
		SurfFill(cx + p(-22), cy + p(5), cx + p(23), cy + p(14));
		WorldNoticeThickLine(cx + p(-20), cy + p(6), cx + p(-18), cy + p(-15), p(4), r, g, b, alpha);
		WorldNoticeThickLine(cx + p(-18), cy + p(-15), cx + p(-6), cy + p(5), p(4), r, g, b, alpha);
		WorldNoticeThickLine(cx + p(-5), cy + p(5), cx, cy + p(-23), p(5), r, g, b, alpha);
		WorldNoticeThickLine(cx, cy + p(-23), cx + p(7), cy + p(5), p(5), r, g, b, alpha);
		WorldNoticeThickLine(cx + p(7), cy + p(5), cx + p(21), cy + p(-15), p(4), r, g, b, alpha);
		WorldNoticeThickLine(cx + p(21), cy + p(-15), cx + p(22), cy + p(6), p(4), r, g, b, alpha);
		SurfColor(255, 255, 230, alpha * 3 / 4);
		SurfFill(cx + p(-18), cy + p(7), cx + p(19), cy + p(9));
		if (perfect) {
			for (int d = 0; d < 3; ++d) {
				SurfLine(cx + p(-36) - d, cy, cx + p(-29) - d, cy);
				SurfLine(cx + p(29) + d, cy, cx + p(36) + d, cy);
			}
		}
	}
	if (g_worldKillFont) {
		const wchar_t* text = melee ? L"MELEE CROWN" : (perfect ? L"PERFECT" : L"CROWN");
		const int tw = SurfTextWFont(g_worldKillFont, text);
		SurfTextAt(g_worldKillFont, cx - tw / 2, cy + p(textured ? 36 : 23), RGB(r, g, b), text);
	}
}

void WorldNoticeDrawActionProgress(int cx, int cy, float frac, float remain) {
	if (frac < 0.f) return;
	if (frac > 1.f) frac = 1.f;
	const int w = 86, h = 9, cut = 7;
	const int x = cx - w / 2, y = cy - 72;
	if (g_worldInteractionStyle == interaction_hud::kPrintStyle) {
		interaction_hud::DrawPrint(x,y,w,h,frac);
		if (g_teamWorldFont) {
			wchar_t time[24]{};
			swprintf_s(time,24,UiText(UiId::Text_e27703b2,L"行动受限中  %.1fs"),remain>0.f ? remain : 0.f);
			SurfTextAt(g_teamWorldFont,cx-SurfTextWFont(g_teamWorldFont,time)/2,y-18,RGB(255,239,208),time);
		}
		return;
	}
	if (const auto skin = interaction_hud::Resolve(g_worldInteractionStyle)) {
		constexpr int plateW = 112;
		const int plateH = interaction_hud::Height(skin, plateW);
		const int top = y + h + 3 - plateH;
		if (interaction_hud::Draw(skin, cx - plateW / 2, top, plateW, plateH, frac)) {
			if (g_teamWorldFont) {
				wchar_t time[24]{};
				swprintf_s(time, 24, UiText(UiId::Text_e27703b2, L"行动受限中  %.1fs"),
					remain > 0.f ? remain : 0.f);
				const int tw = SurfTextWFont(g_teamWorldFont, time);
				SurfTextAt(g_teamWorldFont, cx - tw / 2, top - 16, RGB(255, 244, 228), time);
			}
			return;
		}
	}
	SurfColor(3, 10, 15, 205);
	TeamHudFillChamfer(x - 3, y - 3, w + 6, h + 6, cut);
	SurfColor(39, 70, 82, 235);
	TeamHudFillChamfer(x, y, w, h, 5);
	int fill = (int)(w * frac + 0.5f);
	if (fill > 0) {
		SurfColor(50, 220, 242, 245);
		SurfFill(x, y, x + fill, y + h);
		SurfColor(210, 255, 255, 210);
		SurfFill(x, y, x + fill, y + 2);
	}
	SurfColor(92, 238, 255, 225);
	SurfLine(x - 7, y + h / 2, x - 2, y + h / 2);
	SurfLine(x + w + 2, y + h / 2, x + w + 7, y + h / 2);
	if (g_teamWorldFont) {
		wchar_t text[24]{};
		swprintf_s(text, 24, UiText(UiId::Text_e27703b2, L"行动受限中  %.1fs"), remain > 0.f ? remain : 0.f);
		const int tw = SurfTextWFont(g_teamWorldFont, text);
		SurfTextAt(g_teamWorldFont, cx - tw / 2, y - 18, RGB(118, 235, 248), text);
	}
}

void WorldNoticeDrawBile(int cx, int cy, int alpha) {
	WorldNoticeDrawTechDiamond(cx, cy, 25, 184, 235, 36, alpha);
	// Acid droplet plus warning slash: bright enough to survive green/brown maps.
	SurfColor(10, 16, 2, alpha * 3 / 4);
	SurfFill(cx - 10, cy - 7, cx + 11, cy + 13);
	SurfColor(190, 246, 42, alpha);
	for (int y = -16; y <= 8; ++y) {
		const int half = y < 0 ? (y + 16) / 2 : 12 - y / 2;
		SurfFill(cx - half, cy + y, cx + half + 1, cy + y + 1);
	}
	SurfColor(248, 255, 196, alpha);
	SurfFill(cx - 3, cy - 7, cx + 1, cy + 5);
	SurfColor(24, 30, 5, alpha);
	SurfFill(cx - 2, cy + 13, cx + 3, cy + 18);
	if (g_teamWorldFont) {
		const wchar_t* text = UiText(UiId::Text_df334bd4, L"胆汁危险");
		const int tw = SurfTextWFont(g_teamWorldFont, text);
		SurfTextAt(g_teamWorldFont, cx - tw / 2, cy + 28, RGB(202, 247, 58), text);
	}
}

void WorldNoticeDrawTankSlayer(int cx, int cy, int alpha) {
	if (!WorldNoticeTryDrawBadge(WorldNoticeBadge::TankSlayer, "skeeto/world_notice/tank_slayer", cx, cy, 36, alpha)) {
		// Heavy crimson hunter crest: fractured outer diamond, horned skull and kill slash.
		WorldNoticeDrawTechDiamond(cx, cy, 34, 255, 52, 34, alpha);
		SurfColor(8, 2, 2, alpha * 4 / 5);
		TeamHudFillChamfer(cx - 25, cy - 22, 50, 47, 9);
		SurfColor(255, 66, 38, alpha);
		WorldNoticeThickLine(cx - 31, cy - 22, cx - 17, cy - 8, 4, 255, 66, 38, alpha);
		WorldNoticeThickLine(cx + 31, cy - 22, cx + 17, cy - 8, 4, 255, 66, 38, alpha);
		// Broad skull silhouette and two angular horns.
		SurfColor(224, 226, 212, alpha);
		for (int y = -15; y <= 9; ++y) {
			const int half = y < -7 ? 13 + (y + 15) : (y > 3 ? 14 - (y - 3) : 20);
			SurfFill(cx - half, cy + y, cx + half + 1, cy + y + 1);
		}
		WorldNoticeThickLine(cx - 15, cy - 10, cx - 28, cy - 24, 6, 224, 226, 212, alpha);
		WorldNoticeThickLine(cx + 15, cy - 10, cx + 28, cy - 24, 6, 224, 226, 212, alpha);
		SurfColor(14, 2, 2, alpha);
		SurfFill(cx - 13, cy - 3, cx - 4, cy + 5);
		SurfFill(cx + 4, cy - 3, cx + 13, cy + 5);
		SurfFill(cx - 3, cy + 6, cx + 4, cy + 13);
		SurfColor(255, 57, 35, alpha);
		SurfFill(cx - 10, cy, cx - 6, cy + 3);
		SurfFill(cx + 6, cy, cx + 10, cy + 3);
		// White-hot diagonal execution slash keeps the badge readable at distance.
		WorldNoticeThickLine(cx - 28, cy + 25, cx + 27, cy - 27, 7, 20, 2, 2, alpha);
		WorldNoticeThickLine(cx - 27, cy + 24, cx + 26, cy - 26, 3, 255, 96, 58, alpha);
		WorldNoticeThickLine(cx - 24, cy + 21, cx + 23, cy - 23, 1, 255, 244, 210, alpha);
	}
	if (g_teamWorldFont) {
		const wchar_t* text = L"TANK SLAYER";
		const int tw = SurfTextWFont(g_teamWorldFont, text);
		SurfTextAt(g_teamWorldFont, cx - tw / 2, cy + 39, RGB(255, 92, 58), text);
	}
}

void WorldNoticeDrawWitchStartle(int cx, int cy, int alpha) {
	// Warning triangle + claw slashes: readable at teammate-head scale without textures.
	const int h = 36, half = 18;
	for (int y = 0; y < h; ++y) {
		const int span = (half * y + h / 2) / h;
		SurfColor(18, 6, 6, alpha * 4 / 5);
		SurfFill(cx - span - 1, cy - 18 + y, cx + span + 2, cy - 17 + y);
	}
	for (int y = 2; y < h - 2; ++y) {
		int span = (half * y + h / 2) / h - 2;
		if (span < 1) continue;
		SurfColor(40, 8, 8, alpha);
		SurfFill(cx - span, cy - 18 + y, cx + span + 1, cy - 17 + y);
	}
	SurfColor(255, 56, 48, alpha);
	for (int y = 0; y < h; ++y) {
		const int span = (half * y + h / 2) / h;
		SurfFill(cx - span, cy - 18 + y, cx - span + 2, cy - 17 + y);
		SurfFill(cx + span - 1, cy - 18 + y, cx + span + 1, cy - 17 + y);
	}
	SurfFill(cx - half, cy + 17, cx + half + 1, cy + 19);
	// Three silver claw marks across the body.
	WorldNoticeThickLine(cx - 8, cy - 2, cx + 10, cy + 8, 3, 236, 228, 214, alpha);
	WorldNoticeThickLine(cx - 10, cy + 3, cx + 8, cy + 13, 3, 236, 228, 214, alpha);
	WorldNoticeThickLine(cx - 6, cy - 7, cx + 11, cy + 3, 3, 236, 228, 214, alpha);
	WorldNoticeThickLine(cx - 7, cy - 2, cx + 9, cy + 8, 1, 255, 80, 70, alpha);
	// Bang at the apex.
	SurfColor(255, 236, 220, alpha);
	SurfFill(cx - 1, cy - 14, cx + 2, cy - 6);
	SurfFill(cx - 1, cy - 4, cx + 2, cy - 2);
	if (g_teamWorldFont) {
		const wchar_t* text = UiText(UiId::Text_284d8661, L"惊扰女巫");
		const int tw = SurfTextWFont(g_teamWorldFont, text);
		SurfTextAt(g_teamWorldFont, cx - tw / 2, cy + 24, RGB(255, 92, 72), text);
	}
}

// Team black-and-white badge: cracked heart + ECG trace + pointer triangle, drawn the way
// the other world notices are (procedural lines and rect spans, no texture). The heart body
// is filled scanline by scanline with the even-odd rule so the notch between the two lobes
// stays open, then split by a zigzag crack and crossed by the red trace.
static int s_bwHeartN = 0;
static float s_bwHeartX[32];
static float s_bwHeartY[32];  // unit heart, x/y in -1..1, y up

static void WorldNoticeBwHeartUnit() {
	if (s_bwHeartN) return;
	// Normalize to the curve's own bounds (y spans -0.971..0.681), so the heart fills the
	// box instead of leaving a third of it empty above the lobes.
	const float yMid = -0.145f, yHalf = 0.826f;
	const int n = 28;
	for (int i = 0; i < n; ++i) {
		const float t = (float)i * 6.2831853f / (float)n;
		const float st = sinf(t), ct = cosf(t);
		const float y = (13.f * ct - 5.f * cosf(2.f * t) - 2.f * cosf(3.f * t)
			- cosf(4.f * t)) / 17.5f;
		s_bwHeartX[i] = 16.f * st * st * st / 16.5f;
		s_bwHeartY[i] = (y - yMid) / yHalf;
	}
	s_bwHeartN = n;
}

void WorldNoticeDrawBlackWhite(int cx, int cy, int alpha, int scalePct, WorldNoticeBadge badge) {
	// Allow up to 400 so the screen self-badge can be 2× the menu scale (100%→200% visual).
	int sc = scalePct > 0 ? scalePct : 140;
	if (sc < 50) sc = 50;
	if (sc > 400) sc = 400;
	auto p = [sc](int v) {
		if (v == 0) return 0;
		const int autoPct = g_hudResolutionScalePct;
		int n = ((v < 0 ? -v : v) * sc * autoPct + 5000) / 10000;
		if (n < 1) n = 1;
		return v < 0 ? -n : n;
	};
	const int a = alpha < 0 ? 0 : (alpha > 255 ? 255 : alpha);
	if (WorldNoticeTryDrawBadge(badge, "skeeto/world_notice/black_white", cx, cy, p(14), a)) return;
	WorldNoticeBwHeartUnit();
	const int halfW = p(10);
	const int halfH = p(11);

	// No panel behind the badge: like the other world notices it stays transparent, and the
	// dark silhouette stroke below is what keeps it readable over bright geometry.
	// Silhouette first, so the filled body keeps a clean dark edge all the way round.
	for (int i = 0; i < s_bwHeartN; ++i) {
		const int j = (i + 1) % s_bwHeartN;
		WorldNoticeThickLine(
			cx + (int)(s_bwHeartX[i] * (float)halfW), cy - (int)(s_bwHeartY[i] * (float)halfH),
			cx + (int)(s_bwHeartX[j] * (float)halfW), cy - (int)(s_bwHeartY[j] * (float)halfH),
			p(1) + 1, 16, 18, 16, a * 3 / 4);
	}

	// Heart body, even-odd spans (two spans on the top rows = the notch).
	float xs[8];
	for (int r = 0; r < halfH * 2; ++r) {
		const int yy = cy - halfH + r;
		const float fy = (float)(cy - yy) / (float)halfH;  // y up: -1 top, +1 bottom
		int nx = 0;
		for (int i = 0; i < s_bwHeartN; ++i) {
			const int j = (i + 1) % s_bwHeartN;
			const float y0 = s_bwHeartY[i], y1 = s_bwHeartY[j];
			if ((y0 <= fy && y1 <= fy) || (y0 > fy && y1 > fy)) continue;
			if (nx >= 8 - 1) break;
			xs[nx++] = s_bwHeartX[i] + (fy - y0) / (y1 - y0) * (s_bwHeartX[j] - s_bwHeartX[i]);
		}
		for (int i = 1; i < nx; ++i) {  // insertion sort, few crossings per row
			const float v = xs[i];
			int k = i - 1;
			while (k >= 0 && xs[k] > v) { xs[k + 1] = xs[k]; --k; }
			xs[k + 1] = v;
		}
		const bool lower = fy < 0.f;
		SurfColor(lower ? 206 : 238, lower ? 210 : 240, lower ? 204 : 234, a);
		for (int i = 0; i + 1 < nx; i += 2) {
			const int xa = cx + (int)(xs[i] * (float)halfW);
			const int xb = cx + (int)(xs[i + 1] * (float)halfW);
			if (xb > xa) SurfFill(xa, yy, xb + 1, yy + 1);
		}
	}

	// Crack: one-pixel bright slit on a two-pixel dark edge, stepping left/right across the
	// heart's full height. Width stays minimal (a heavier stroke tears the 28 px heart);
	// the sideways amplitude is what makes it read as a split.
	for (int i = 0; i < 7; ++i) {
		const int y0 = cy - halfH + p(2) + i * p(3);
		const int y1 = y0 + p(3);
		if (y1 > cy + halfH - p(1)) break;  // never run past the tip
		const int off = (i % 2 == 0) ? -p(2) : p(2);
		WorldNoticeThickLine(cx + off, y0, cx + off, y1, p(1) + 1, 20, 22, 20, a * 3 / 4);
		WorldNoticeThickLine(cx + off, y0, cx + off, y1, p(1) + 1, 252, 252, 248, a);
	}

	// ECG trace across the middle, one dark pixel under it so it reads over the crack
	// without cutting the heart in half.
	const int lx = cx - p(14), my = cy + p(1), st = p(2);
	const int pts[8][2] = {
		{ lx, my }, { lx + st * 3, my }, { lx + st * 4, my - p(3) },
		{ lx + st * 5, my + p(6) }, { lx + st * 6, my - p(5) },
		{ lx + st * 7, my }, { cx + p(14), my }, { cx + p(14), my }
	};
	for (int i = 0; i + 1 < 7; ++i)
		WorldNoticeThickLine(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1],
			p(1) + 1, 14, 4, 4, a * 3 / 4);
	for (int i = 0; i + 1 < 7; ++i)
		WorldNoticeThickLine(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1],
			p(1), 255, 52, 46, a);
}

void WorldNoticePaint() {
	if ((!g_optWorldFriendlyFire && !g_optWorldWitchKill && !g_optWorldTankKill
		&& !g_optWorldRescue && !g_optWorldMeleeSkeet && !g_optWorldLevel
		&& !g_optWorldSkeet && !g_optWorldTongueCut && !g_optWorldMeleeCrown
		&& !g_optWorldCrown && !g_optWorldActionProgress && !g_optWorldBileMark
		&& !g_optWorldBlackWhite
		&& !g_optWorldTankSlayer && !g_optWorldWitchStartle && !g_optWorldRockSkeet) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading() || g_hudPostMissionQuiet) return;
	const DWORD now = SkeetoAnimationMs();
	// Trophy options keep BossDmg baseline/settle alive even when the board HUD is off.
	if (g_optWorldTankKill || g_optWorldWitchKill)
		BossDmgBoardPump(GetTickCount());
	WorldNoticeControlTick();
	if (g_worldFfNotice.until && now >= g_worldFfNotice.until) g_worldFfNotice = {};
	if (g_worldWitchNotice.until && now >= g_worldWitchNotice.until) g_worldWitchNotice = {};
	if (g_worldTankNotice.until && now >= g_worldTankNotice.until) g_worldTankNotice = {};
	if (g_worldRescueNotice.until && now >= g_worldRescueNotice.until) g_worldRescueNotice = {};
	if (g_worldMeleeSkeetNotice.until && now >= g_worldMeleeSkeetNotice.until) g_worldMeleeSkeetNotice = {};
	if (g_worldLevelNotice.until && now >= g_worldLevelNotice.until) g_worldLevelNotice = {};
	if (g_worldSkeetNotice.until && now >= g_worldSkeetNotice.until) g_worldSkeetNotice = {};
	if (g_worldTongueCutNotice.until && now >= g_worldTongueCutNotice.until) g_worldTongueCutNotice = {};
	if (g_worldCrownNotice.until && now >= g_worldCrownNotice.until) { g_worldCrownNotice = {}; g_worldCrownKind = 0; }
	if (g_worldTankSlayerNotice.until && now >= g_worldTankSlayerNotice.until) g_worldTankSlayerNotice = {};
	if (g_optWorldWitchStartle) {
		bool anyStartle = false;
		for (int i = 0; i < kTeamHudMax; ++i) {
			if (g_worldWitchStartleNotice[i].until && now >= g_worldWitchStartleNotice[i].until)
				g_worldWitchStartleNotice[i] = {};
			if (g_worldWitchStartleNotice[i].until) anyStartle = true;
		}
		g_worldWitchStartleAny = anyStartle;
	} else if (g_worldWitchStartleAny) {
		memset(g_worldWitchStartleNotice, 0, sizeof(g_worldWitchStartleNotice));
		g_worldWitchStartleAny = false;
	}
	const bool rockSkeet = WorldNoticeRockSkeetActive(now);
	if (!g_worldFfNotice.until && !g_worldWitchNotice.until && !g_worldTankNotice.until
		&& !g_worldRescueNotice.until && !g_worldMeleeSkeetNotice.until && !g_worldLevelNotice.until
		&& !g_worldSkeetNotice.until && !g_worldTongueCutNotice.until && !g_worldCrownNotice.until
		&& !g_worldTankSlayerNotice.until && !g_optWorldActionProgress && !g_optWorldBileMark
		&& !g_optWorldBlackWhite
		&& !g_worldWitchStartleAny && !rockSkeet) return;
	if (!MenuEnsureSurf()) return;
	if (!g_teamWorldFont)
		g_teamWorldFont = SurfAcquireFixedFont<14, 700, kFontFlagAntiAlias | kFontFlagDropShadow>();
	const bool closeKillActive = g_worldMeleeSkeetNotice.until || g_worldLevelNotice.until
		|| g_worldCrownNotice.until || rockSkeet;
	if (closeKillActive) {
		const int want = HudScalePx(16, 140);
		if (!g_worldKillFont || g_worldKillFontTall != want) {
			static SurfOwnedHudFont worldKillFont;
			g_worldKillFont = SurfAcquireOwnedHudFont(worldKillFont, want, 800,
				kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline);
			g_worldKillFontTall = g_worldKillFont ? want : 0;
		}
	}
	int sw = 0, sh = 0;
	if (!g_teamWorldFont || !SurfGetScreenSize(&sw, &sh)) return;
	WorldNoticeState* notices[4] = { &g_worldFfNotice, &g_worldWitchNotice, &g_worldTankNotice, &g_worldRescueNotice };
	for (int kind = 0; kind < 4; ++kind) {
		WorldNoticeState& n = *notices[kind];
		if (!n.until || now >= n.until) { n = {}; continue; }
		if ((kind == 0 && !g_optWorldFriendlyFire) || (kind == 1 && !g_optWorldWitchKill)
			|| (kind == 2 && !g_optWorldTankKill) || (kind == 3 && !g_optWorldRescue)) {
			n = {};
			continue;
		}
		float sx = 0.f, sy = 0.f;
		if (!WorldNoticeHeadScreen(n.ent, &sx, &sy, sw, sh)) continue;
		const DWORD life = n.until - n.born;
		const DWORD left = n.until - now;
		int alpha = 245;
		if (life && left < 350u) alpha = 80 + (int)(165u * left / 350u);
		const int cx = (int)(sx + 0.5f);
		const int cy = (int)(sy + 0.5f) - (kind == 0 ? 72 : (kind == 3 ? 82 : 104));
		if (kind == 0) WorldNoticeDrawFriendlyFire(cx, cy, alpha);
		else if (kind == 3) WorldNoticeDrawRescue(cx, cy, alpha);
		else WorldNoticeDrawTrophy(cx, cy, alpha, kind == 1 ? L"WITCH" : L"TANK");
	}
	WorldInfectedNoticeState* infected[4] = { &g_worldMeleeSkeetNotice, &g_worldLevelNotice,
		&g_worldSkeetNotice, &g_worldTongueCutNotice };
	const bool enabled[4] = { g_optWorldMeleeSkeet, g_optWorldLevel, g_optWorldSkeet, g_optWorldTongueCut };
	for (int kind = 0; kind < 4; ++kind) {
		WorldInfectedNoticeState& n = *infected[kind];
		if (!enabled[kind]) { n = {}; continue; }
		if (!n.until || now >= n.until) continue;
		float sx = 0.f, sy = 0.f;
		const bool closeKill = kind == 0 || kind == 1;
		if (closeKill) {
			if (!WorldNoticeProjectCloseKill(n.world, &sx, &sy, sw, sh)) continue;
		} else if (!LocalPlayWorldToScreen(n.world, &sx, &sy, sw, sh)) continue;
		// These achievements are earned at point-blank range. Keep them below the
		// upper-crosshair fallback/kill anchor so the badge does not sit too high.
		if (kind == 0)
			sy += (float)WorldNoticeKillPx(52);
		else if (kind == 1)
			sy += (float)WorldNoticeKillPx(46);
		const DWORD left = n.until - now;
		int alpha = left < 350u ? 80 + (int)(165u * left / 350u) : 245;
		const int cx = (int)(sx + 0.5f);
		const int cy = (int)(sy + 0.5f);
		if (kind == 0) WorldNoticeDrawMeleeSkeet(cx, cy, alpha);
		else if (kind == 1) WorldNoticeDrawLevel(cx, cy, alpha);
		else if (kind == 2) WorldNoticeDrawSkeet(cx, cy, alpha);
		else WorldNoticeDrawTongueCut(cx, cy, alpha);
	}
	if (g_worldCrownNotice.until && now < g_worldCrownNotice.until) {
		const bool enabled = (g_worldCrownKind == 1) ? g_optWorldMeleeCrown : g_optWorldCrown;
		if (!enabled) { g_worldCrownNotice = {}; g_worldCrownKind = 0; }
		else {
			float sx = 0.f, sy = 0.f;
			if (WorldNoticeProjectCloseKill(g_worldCrownNotice.world, &sx, &sy, sw, sh)) {
				const DWORD left = g_worldCrownNotice.until - now;
				const int alpha = left < 350u ? 80 + (int)(165u * left / 350u) : 245;
				WorldNoticeDrawCrown((int)(sx + 0.5f), (int)(sy + 0.5f), alpha, g_worldCrownKind);
			}
		}
	}
	if (rockSkeet) {
		float sx = 0.f, sy = 0.f;
		if (!g_worldRockSkeetAnchored || !LocalPlayWorldToScreen(g_worldRockSkeet.world, &sx, &sy, sw, sh)) {
			sx = sw * .5f;
			sy = sh * .5f + WorldNoticeKillPx(76);
		}
		const DWORD left = g_worldRockSkeet.until - now;
		const int alpha = left < 350u ? 80 + int(165u * left / 350u) : 245;
		WorldNoticeDrawRockSkeet(int(sx + .5f), int(sy + .5f), alpha);
	}
	if (g_optWorldTankSlayer && g_worldTankSlayerNotice.until && now < g_worldTankSlayerNotice.until) {
		float sx = 0.f, sy = 0.f;
		if (LocalPlayWorldToScreen(g_worldTankSlayerNotice.world, &sx, &sy, sw, sh)) {
			const DWORD left = g_worldTankSlayerNotice.until - now;
			const int alpha = left < 400u ? 70 + (int)(175u * left / 400u) : 245;
			WorldNoticeDrawTankSlayer((int)(sx + 0.5f), (int)(sy + 0.5f), alpha);
		}
	}
	if (g_optWorldActionProgress) {
		for (int i = 0; i < kTeamHudMax; ++i) {
			const TeamHudSlot& s = g_teamHudSlots[i];
			if (!s.present || s.dead || s.actionProgress < 0.f) continue;
			float sx = 0.f, sy = 0.f;
			if (WorldNoticeHeadScreen(s.ent, &sx, &sy, sw, sh))
				WorldNoticeDrawActionProgress((int)(sx + 0.5f), (int)(sy + 0.5f), s.actionProgress, s.actionRemain);
		}
	}
	if (g_optWorldBlackWhite) {
		// State-driven, so the badge lives as long as the state does. Black and white is the
		// second-revive state, i.e. exactly m_bIsOnThirdStrike — the same netprop the team
		// card already renders as its 「危」 label. It sits directly above the teammate's
		// world bar: that cluster's top row is sy-35 (HP text), so the badge bottom stays at
		// sy-38 and it is centred on the bar, whose own centre is sx-7.
		static DWORD s_bwSince[kTeamHudMax]{};
		static DWORD s_bwUntil[kTeamHudMax]{};
		static int s_bwLogs = 0;
		const DWORD holdMs = 260;
		const int halfW = WorldNoticeKillPx(10);
		const int halfH = WorldNoticeKillPx(11);
		for (int i = 0; i < kTeamHudMax; ++i) {
			const TeamHudSlot& s = g_teamHudSlots[i];
			if (s.present && !s.dead && !s.incap && s.third) {
				if (!s_bwSince[i]) {
					s_bwSince[i] = now;
					if (s_bwLogs < 8) {
						++s_bwLogs;
						Log("world-bw: ent=%d hp=%d temp=%d incap=%d", s.ent, s.hp, s.tempHp, s.incap ? 1 : 0);
					}
				}
				s_bwUntil[i] = now + holdMs;
			} else if (!s_bwUntil[i] || now > s_bwUntil[i]) {
				s_bwSince[i] = 0;
				s_bwUntil[i] = 0;
				continue;
			}
			if (s.isLocal) continue;
			float sx = 0.f, sy = 0.f;
			if (!WorldNoticeHeadScreen(s.ent, &sx, &sy, sw, sh)) continue;
			const DWORD age = now - s_bwSince[i];
			const DWORD left = (s_bwUntil[i] > now) ? (s_bwUntil[i] - now) : 0u;
			int alpha = 240;
			if (age < 180u) alpha = 40 + (int)(200u * age / 180u);
			else if (left < 220u) alpha = 40 + (int)(200u * left / 220u);
			const int cx = (int)(sx + 0.5f) - 7;
			const int cy = (int)(sy + 0.5f) - 53;
			if (cx + halfW + 4 < 0 || cx - halfW - 4 > sw
				|| cy + halfH + 4 < 0 || cy - halfH - 4 > sh) continue;
			WorldNoticeDrawBlackWhite(cx, cy, alpha, 140, WorldNoticeBadge::BlackWhite);
		}
	}
	if (g_optWorldBileMark) {
		bool anyBile = false;
		for (int i = 0; i < kTeamHudMax; ++i) {
			WorldBileNoticeState& bile = g_worldBileNotices[i];
			if (!bile.ent) continue;
			if (!WorldNoticeSurvivorEnt(bile.ent)) { bile = {}; continue; }
			anyBile = true;
			float sx = 0.f, sy = 0.f;
			if (!WorldNoticeHeadScreen(bile.ent, &sx, &sy, sw, sh)) continue;
			const DWORD age = now - bile.born;
			const int pulse = 210 + (int)((age / 90u) % 2u) * 35;
			WorldNoticeDrawBile((int)(sx + 0.5f), (int)(sy + 0.5f) - 88, pulse);
		}
		g_worldBileAnyActive = anyBile;
	}
	if (g_optWorldWitchStartle && g_worldWitchStartleAny) {
		bool anyStartle = false;
		for (int i = 0; i < kTeamHudMax; ++i) {
			WorldNoticeState& n = g_worldWitchStartleNotice[i];
			if (!n.until || now >= n.until) { n = {}; continue; }
			if (!WorldNoticeSurvivorEnt(n.ent)) { n = {}; continue; }
			anyStartle = true;
			float sx = 0.f, sy = 0.f;
			if (!WorldNoticeHeadScreen(n.ent, &sx, &sy, sw, sh)) continue;
			const DWORD life = n.until - n.born;
			const DWORD left = n.until - now;
			int alpha = 245;
			if (life && left < 400u) alpha = 70 + (int)(175u * left / 400u);
			WorldNoticeDrawWitchStartle((int)(sx + 0.5f), (int)(sy + 0.5f) - 96, alpha);
		}
		g_worldWitchStartleAny = anyStartle;
	}
}

void WorldNoticeSetFriendlyFire(int attackerEnt) {
	if (!g_optWorldFriendlyFire || !WorldNoticeSurvivorEnt(attackerEnt)) return;
	const DWORD now = SkeetoAnimationMs();
	g_worldFfNotice.ent = attackerEnt;
	g_worldFfNotice.born = now;
	g_worldFfNotice.until = now + 2200u;
}

void WorldNoticeBossDmgClearTrophyState() {
	g_worldTankTrophyFallback = 0;
	g_worldWitchTrophyFallback = 0;
}

void WorldNoticeBossDmgApplyTrophy(bool tank, int topEnt) {
	WorldNoticeState& notice = tank ? g_worldTankNotice : g_worldWitchNotice;
	int chosen = WorldNoticeSurvivorEnt(topEnt) ? topEnt : 0;
	const int fallback = tank ? g_worldTankTrophyFallback : g_worldWitchTrophyFallback;
	if (!chosen && WorldNoticeSurvivorEnt(fallback)) chosen = fallback;
	if (tank) g_worldTankTrophyFallback = 0;
	else g_worldWitchTrophyFallback = 0;
	if (!chosen) return;
	const DWORD now = SkeetoAnimationMs();
	notice.ent = chosen;
	notice.born = now;
	notice.until = now + 5000u;
}
