#include "clientux/combat/skeeto_damage_kill_hud.h"
#include "clientux/combat/skeeto_si_health.h"
#include "clientux/combat/skeeto_damage_events_queue.h"
#include "clientux/combat/skeeto_si_health_bus_externs.h"
#include "clientux/combat/skeeto_hit_feedback.h"
#include "clientux/combat/skeeto_hit_feedback_runtime_externs.h"
#include "clientux/combat/skeeto_cf_feedback_runtime.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include "settings/skeeto_hit_feedback_settings.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "clientux/combat/skeeto_client_dmg_num_externs.h"
#include "settings/skeeto_client_visual_settings.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "shared/skeeto_recv_proxy.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_memread.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "settings/skeeto_clientux_settings.h"
#include "shared/skeeto_ui_text.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

// Phase F-extra wave 6: SI HP proxy, drop queue, checkpoint boss dmg, infected HP bar.
static int g_lastHealth[65]{};
static bool g_healthInit[65]{};
static RecvVarProxyFn g_origHealthProxy = nullptr;
static int g_healthProxyHooks = 0;
static int g_ckptDmgTankLast = -1;
static int g_ckptDmgWitchLast = -1;
static bool g_ckptDmgHaveSample = false;
int g_ckptWitchCachedId = 0;
int g_ckptTankCachedId = 0;

extern int g_witchId[8];

static bool NeedHealthProxyWorkLocal() {
	return HitModeSiAllowed() || WorldNoticeAirborneTrackingWanted() || CfFeedbackWanted();
}

static void LocalPlayResolveClientProps();
static void LocalPlayClearHpTrack();
static void LocalPlayBuildGauge(int nowHp, int maxHp, const wchar_t* name);
static void LocalPlayMarkLocalSi(int ent, void* entity, unsigned generation);
static void LocalPlayMarkSiDead(int uid, int ent);
static void LocalPlayNotifySiHp(void* ent, int objectId, int newHp, int userid);

struct HpAimCache {
	bool attempted = false;
	bool valid = false;
	float eye[3]{};
	float forward[3]{};
};
static void OnSiHealthDecreased(void* ent, int objectId, int oldHp, int newHp, bool gun, HpAimCache& aim);

static DWORD g_hitDetectEnableAt = 0;
std::atomic_bool g_hitDetectArmed{false};

void SiHealthHitArmTick(bool playable) {
	if (!playable) {
		if (g_hitDetectEnableAt || g_hitDetectArmed.load(std::memory_order_relaxed)) {
			g_hitDetectEnableAt = 0;
			g_hitDetectArmed.store(false, std::memory_order_relaxed);
		}
		return;
	}
	if (!g_hitDetectEnableAt || !SkeetoFeaturesOn()
		|| (LONG)(GetTickCount() - g_hitDetectEnableAt) < 0)
		return;
	g_hitDetectEnableAt = 0;
	g_hitDetectArmed.store(true, std::memory_order_relaxed);
	Log("recv-hit ARMED");
}

void SiHealthProxyResolveBegin() {
	g_healthProxyHooks = 0;
	g_origHealthProxy = nullptr;
}

int SiHealthProxyHookCount() { return g_healthProxyHooks; }

static constexpr int kSiHpLimit = 1000000;
static int g_hpMax[65]{};
static int g_hpZc[65]{};
static void* g_hpEntity[65]{};
static std::atomic_int g_hpLifeUid[65]{};
static std::atomic_uint g_hpLifeSpawn[65]{};
static std::atomic_bool g_hpLifeDead[65]{};
static unsigned g_hpSeenSpawn[65]{};
int g_hpTrackEnt = 0;
static int g_hpTrackUid = 0;
static void* g_hpTrackEntity = nullptr;
static unsigned g_hpTrackSpawn = 0;
static int g_hpTrackNow = 0;
static int g_hpTrackMax = 1;
static int g_hpTrackZc = 0;
DWORD g_hpTrackUntil = 0;
static wchar_t g_hpTrackName[32]{};
static int g_hpLocalSiEnt = 0;
static void* g_hpLocalSiEntity = nullptr;
static unsigned g_hpLocalSiGeneration = 0;
static DWORD g_hpLocalSiUntil = 0;

enum { kHpDropMax = 32 };
struct HpDropJob {
	int objectId;
	void* entity;
	int localEnt;
	unsigned epoch;
	unsigned generation;
	unsigned hpSpawn;
	DWORD sampledAt;
	int oldHp;
	int newHp;
	int team;
	uint8_t gun;
};
static HpDropJob g_hpDrops[kHpDropMax];
int g_hpDropN = 0;
std::atomic_bool g_hpDropsPending{false};

// A health reset/heal invalidates older drop work, including common same-address
// respawns. This is an observed HP generation, not an engine handle serial.
static std::atomic<unsigned> g_hpEntityGeneration[65]{};
unsigned SiDamageGeneration(int ent) { return g_hpEntityGeneration[ent].load(std::memory_order_relaxed); }
unsigned SiDamageEpoch() { return g_feedbackQueueEpoch.load(std::memory_order_relaxed); }
static void EnqueueHpDrop(const HpDropJob& job) {
	if (g_optPauseSampling) return;
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	if (job.epoch == g_feedbackQueueEpoch.load(std::memory_order_relaxed) && g_hpDropN < kHpDropMax) {
		g_hpDrops[g_hpDropN++] = job;
		g_hpDropsPending.store(true, std::memory_order_release);
	}
	LeaveCriticalSection(&g_fxHpCs);
}

static void HookedHealthProxy(const void* pData, void* pStruct, void* pOut) {
	const unsigned epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
	// Read old HP without VirtualQuery — this runs on every networked HP update.
	int oldHp = 0;
	if (pStruct && g_offHealth >= 0 && g_offHealth <= 0x4000)
		oldHp = *(int*)((uint8_t*)pStruct + g_offHealth);

	if (g_origHealthProxy)
		g_origHealthProxy(pData, pStruct, pOut);
	else if (pOut && pData)
		*(int*)pOut = ((const RecvProxyDataPod*)pData)->valueInt;

	if (!SkeetoFeaturesOn()) return;

	if (!pData || !pStruct) return;
	if (!g_ready.load()) return;
	if (!NeedHealthProxyWorkLocal() && !g_optClientInfectedHp && !(g_optClientDmgNum || DamageKillHudNeedsSpecialDamage())) return;
	const int newHp = ((const RecvProxyDataPod*)pData)->valueInt;
	const int objectId = ((const RecvProxyDataPod*)pData)->objectId;
	if (objectId <= 0 || objectId > 64 || newHp > kSiHpLimit || oldHp > kSiHpLimit) return;
	// Publish even between Paints and without a local shot: zero HP must survive
	// a later corpse HP reset. No engine calls or HUD mutation in recv.
	if (g_optClientInfectedHp && newHp <= 0
		&& g_hpLifeUid[objectId].load(std::memory_order_relaxed) > 0
		&& g_offTeam >= 0 && g_offTeam <= 0x4000
		&& *(int*)((uint8_t*)pStruct + g_offTeam) == 3)
		g_hpLifeDead[objectId].store(true, std::memory_order_release);
	if (newHp < 0) return;
	if (newHp >= oldHp || oldHp <= 0) {
		if (newHp > oldHp)
			g_hpEntityGeneration[objectId].fetch_add(1, std::memory_order_relaxed);
		return;
	}
	if (!FeedbackLocalSurvivorActive()) return;
	if (!g_hitDetectArmed.load() && !g_optClientInfectedHp && !(g_optClientDmgNum || DamageKillHudNeedsSpecialDamage())) return;

	DWORD now = GetTickCount();
	const DWORD gunAt = g_lastLocalGunImpactAt.load(std::memory_order_relaxed);
	const bool recentGun = gunAt && (now - gunAt < 180);
	const DWORD meleeUntil = g_meleeAttackUntil.load(std::memory_order_relaxed);
	const bool recentMelee = meleeUntil && (LONG)(meleeUntil - now) >= 0;
	if (!recentGun && !recentMelee) return;

	const int team = (g_offTeam >= 0 && g_offTeam <= 0x4000)
		? *(int*)((uint8_t*)pStruct + g_offTeam) : -1;


	HpDropJob job{};
	job.objectId = objectId;
	job.entity = pStruct;
	job.localEnt = g_dbgLocalEnt.load(std::memory_order_relaxed);
	job.epoch = epoch;
	job.generation = g_hpEntityGeneration[objectId].load(std::memory_order_relaxed);
	job.hpSpawn = g_hpLifeSpawn[objectId].load(std::memory_order_acquire);
	job.sampledAt = now;
	job.oldHp = oldHp;
	job.newHp = newHp;
	job.team = team;
	job.gun = recentGun ? 1 : 0;
	if (team == 3 && (HitModeSiAllowed() || g_optClientInfectedHp || (g_optClientDmgNum || DamageKillHudNeedsSpecialDamage()) || WorldNoticeAirborneTrackingWanted())) {
		EnqueueHpDrop(job);
	}
}

bool SiHealthHookRecvTable(RecvTable* table, const char* className) {
	uint8_t* prop = FindRecvProp(table, "m_iHealth");
	if (!prop) return false;
	auto* pProxy = (RecvVarProxyFn*)(prop + 0x20);
	if (!IsExec((void*)*pProxy)) return false;
	if (*pProxy == &HookedHealthProxy) return true;
	if (!g_origHealthProxy)
		g_origHealthProxy = *pProxy;
	*pProxy = &HookedHealthProxy;
	++g_healthProxyHooks;
	Log("hooked m_iHealth proxy on %s", className ? className : "?");
	return true;
}
// No Trace: only test the damaged object's direction against the Paint view.
// All HP candidates share one eye/angle sample; gun and melee keep their ranges.
static bool HpAimHitConfirm(void* ent, float maxDist, float minDot, HpAimCache& cache) {
	if (!cache.attempted) {
		cache.attempted = true;
		if (!LocalEyePos(cache.eye)) return false;
		float angles[3]{};
		EngGetViewAngles(angles);
		AngleVectors(angles[0], angles[1], cache.forward);
		cache.valid = true;
	}
	if (!cache.valid) return false;
	const float* o = (const float*)((const uint8_t*)ent + g_offOrigin);
	const float dx = o[0] - cache.eye[0], dy = o[1] - cache.eye[1], dz = o[2] + 40.f - cache.eye[2];
	const float len = sqrtf(dx * dx + dy * dy + dz * dz);
	if (!std::isfinite(len) || len < 1.f || len > maxDist) return false;
	const float dot = (dx * cache.forward[0] + dy * cache.forward[1] + dz * cache.forward[2]) / len;
	return std::isfinite(dot) && dot >= minDot;
}
void CheckpointDmgReset() {
	g_ckptDmgTankLast = -1;
	g_ckptDmgWitchLast = -1;
	g_ckptDmgHaveSample = false;
}

static bool CheckpointDmgWanted() {
	if (g_offCheckpointDamageToTank < 0 && g_offCheckpointDamageToWitch < 0)
		return false;
	return HitModeSiAllowed() || HitModeCiAllowed() || g_optClientDmgNum
		|| DamageKillHudNeedsSpecialDamage() || CfFeedbackWanted();
}

static bool CheckpointTankReadPos(int id, void** outEnt, float* outPos) {
	if (id <= 0 || id > 32) return false;
	if (!g_entlist || g_offTeam < 0 || g_offZombieClass < 0 || g_offLifeState < 0
		|| g_offOrigin < 0 || g_offOrigin > 0x4000)
		return false;
	void* e = EntGet(id);
	if (!EntReadable(e) || !EntNetworkable(id)) return false;
	const int* team = (const int*)((const uint8_t*)e + g_offTeam);
	const int* zc = (const int*)((const uint8_t*)e + g_offZombieClass);
	const uint8_t* life = (const uint8_t*)e + g_offLifeState;
	if (!PtrCommitted(team) || !PtrCommitted(zc) || !PtrCommitted(life)) return false;
	if (*team != 3 || *zc != 8 || *life != 0) return false;
	const float* o = (const float*)((const uint8_t*)e + g_offOrigin);
	if (!PtrCommitted(o)) return false;
	if (outEnt) *outEnt = e;
	if (outPos) { outPos[0] = o[0]; outPos[1] = o[1]; outPos[2] = o[2]; }
	return true;
}

// Checkpoint totals do not name which Tank was hit. With several alive: HP-bar
// lock → recent nearby impact → aim cone (min score) → prior cache. Never the
// lowest entity index just because it appears first.
static int CheckpointFindAliveTank(void** outEnt, float* outPos) {
	if (outEnt) *outEnt = nullptr;
	int ids[8]{};
	void* ents[8]{};
	float poss[8][3]{};
	int n = 0;
	for (int i = 1; i <= 32 && n < 8; ++i) {
		if (!CheckpointTankReadPos(i, &ents[n], poss[n])) continue;
		ids[n++] = i;
	}
	if (n <= 0) {
		g_ckptTankCachedId = 0;
		return 0;
	}
	int pick = 0;
	if (n > 1) {
		bool chose = false;
		auto tryId = [&](int want) {
			if (want <= 0 || chose) return;
			for (int i = 0; i < n; ++i) {
				if (ids[i] != want) continue;
				pick = i;
				chose = true;
				return;
			}
		};
		// Visible SI HP bar first (what the player is watching), then combat lock.
		if (g_hpTrackEnt > 0 && g_hpTrackZc == 8 && g_hpTrackUntil
			&& (LONG)(GetTickCount() - g_hpTrackUntil) < 0)
			tryId(g_hpTrackEnt);
		tryId(g_hpLocalSiEnt);
		if (!chose && g_haveImpactPos) {
			const DWORD gunAt = g_lastLocalGunImpactAt.load(std::memory_order_relaxed);
			const DWORD nowImp = GetTickCount();
			if (gunAt && nowImp - gunAt < 500u) {
				constexpr float kMaxDist2 = 180.f * 180.f;
				float best = kMaxDist2;
				for (int i = 0; i < n; ++i) {
					const float dx = poss[i][0] - g_lastImpactPos[0];
					const float dy = poss[i][1] - g_lastImpactPos[1];
					const float dz = poss[i][2] + 40.f - g_lastImpactPos[2];
					const float d2 = dx * dx + dy * dy + dz * dz;
					if (d2 < best) { best = d2; pick = i; chose = true; }
				}
			}
		}
		if (!chose) {
			float eye[3]{};
			float forward[3]{};
			// ~35° cone — do not force-pick a Tank behind / beside the crosshair.
			float bestScore = 0.82f;
			if (LocalEyePos(eye)) {
				float angles[3]{};
				EngGetViewAngles(angles);
				AngleVectors(angles[0], angles[1], forward);
				for (int i = 0; i < n; ++i) {
					const float dx = poss[i][0] - eye[0];
					const float dy = poss[i][1] - eye[1];
					const float dz = poss[i][2] + 40.f - eye[2];
					const float len = sqrtf(dx * dx + dy * dy + dz * dz);
					if (len <= 1.f) continue;
					const float score = (dx * forward[0] + dy * forward[1] + dz * forward[2]) / len;
					if (score > bestScore) {
						bestScore = score;
						pick = i;
						chose = true;
					}
				}
			}
		}
		if (!chose)
			tryId(g_ckptTankCachedId);
		if (!chose) pick = 0;
	}
	g_ckptTankCachedId = ids[pick];
	if (outEnt) *outEnt = ents[pick];
	if (outPos) {
		outPos[0] = poss[pick][0];
		outPos[1] = poss[pick][1];
		outPos[2] = poss[pick][2];
	}
	return ids[pick];
}

// O(1)/O(8): cached Trace id, then g_witchId slots. Never scan EntHighestIndex here.
static bool CheckpointWitchReadPos(int id, void** outEnt, float* outPos) {
	if (id <= 0 || id >= 2048) return false;
	if (!IsWitchClass(EntNetClassName(id))) return false;
	void* e = EntGet(id);
	if (!EntReadable(e)) return false;
	if (g_offLifeStateCommon >= 0 && g_offLifeStateCommon <= 0x4000) {
		const uint8_t* life = (const uint8_t*)e + g_offLifeStateCommon;
		if (!PtrCommitted(life) || *life != 0) return false;
	}
	const int orgOff = (g_offOriginCommon >= 0 && g_offOriginCommon <= 0x4000)
		? g_offOriginCommon : g_offOrigin;
	if (orgOff < 0 || orgOff > 0x4000) return false;
	const float* o = (const float*)((const uint8_t*)e + orgOff);
	if (!PtrCommitted(o)) return false;
	if (outEnt) *outEnt = e;
	if (outPos) { outPos[0] = o[0]; outPos[1] = o[1]; outPos[2] = o[2]; }
	return true;
}

static int CheckpointFindWitchTarget(void** outEnt, float* outPos) {
	if (outEnt) *outEnt = nullptr;
	if (!g_entlist) return 0;

	if (CheckpointWitchReadPos(g_ckptWitchCachedId, outEnt, outPos))
		return g_ckptWitchCachedId;

	float eye[3]{};
	float forward[3]{};
	const bool haveAim = LocalEyePos(eye);
	if (haveAim) {
		float angles[3]{};
		EngGetViewAngles(angles);
		AngleVectors(angles[0], angles[1], forward);
	}

	int bestId = 0;
	void* bestE = nullptr;
	float bestPos[3]{};
	float bestScore = -1e30f;
	for (int i = 0; i < 8; ++i) {
		const int id = g_witchId[i];
		void* e = nullptr;
		float pos[3]{};
		if (!CheckpointWitchReadPos(id, &e, pos)) continue;
		float score = 0.f;
		if (haveAim) {
			const float dx = pos[0] - eye[0], dy = pos[1] - eye[1], dz = pos[2] + 40.f - eye[2];
			const float len = sqrtf(dx * dx + dy * dy + dz * dz);
			if (len > 1.f)
				score = (dx * forward[0] + dy * forward[1] + dz * forward[2]) / len;
		}
		if (!bestId || score > bestScore) {
			bestId = id;
			bestE = e;
			bestPos[0] = pos[0]; bestPos[1] = pos[1]; bestPos[2] = pos[2];
			bestScore = score;
		}
	}
	if (!bestId) {
		g_ckptWitchCachedId = 0;
		return 0;
	}
	g_ckptWitchCachedId = bestId;
	if (outEnt) *outEnt = bestE;
	if (outPos) { outPos[0] = bestPos[0]; outPos[1] = bestPos[1]; outPos[2] = bestPos[2]; }
	return bestId;
}

// Paint / game thread. O(1) when options off; two int reads on local survivor when on.
// Positive local deltas drive Tank/Witch hit FX and damage numbers (own hits only).
void SiHealthCheckpointDmgPaintPump() {
	if (!CheckpointDmgWanted()) {
		if (g_ckptDmgHaveSample) CheckpointDmgReset();
		return;
	}
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
		|| !FeedbackLocalSurvivorActive() || !g_engine || !EngInGame()) {
		if (g_ckptDmgHaveSample) CheckpointDmgReset();
		return;
	}
	const int local = g_dbgLocalEnt.load(std::memory_order_relaxed);
	if (local <= 0) { CheckpointDmgReset(); return; }
	void* me = EntGet(local);
	if (!EntReadable(me)) { CheckpointDmgReset(); return; }

	int tankDmg = -1, witchDmg = -1;
	if (g_offCheckpointDamageToTank >= 0 && g_offCheckpointDamageToTank <= 0x4000) {
		int* p = (int*)((uint8_t*)me + g_offCheckpointDamageToTank);
		if (!PtrCommitted(p)) return;
		tankDmg = *p;
		if (tankDmg < 0 || tankDmg > 1000000) return;
	}
	if (g_offCheckpointDamageToWitch >= 0 && g_offCheckpointDamageToWitch <= 0x4000) {
		int* p = (int*)((uint8_t*)me + g_offCheckpointDamageToWitch);
		if (!PtrCommitted(p)) return;
		witchDmg = *p;
		if (witchDmg < 0 || witchDmg > 1000000) return;
	}

	if (!g_ckptDmgHaveSample) {
		g_ckptDmgTankLast = tankDmg;
		g_ckptDmgWitchLast = witchDmg;
		g_ckptDmgHaveSample = true;
		return;
	}
	// Reuse the HP-attribution timestamps: bullet_impact and melee/chainsaw
	// sampling, never weapon_fire. Only gate Hit FX; always advance totals below.
	const bool bossHitAllowed = !(HitModeSiAllowed() || HitModeCiAllowed())
		|| HitFeedbackBossActiveAttack(GetTickCount());

	if (tankDmg >= 0 && g_ckptDmgTankLast >= 0 && tankDmg > g_ckptDmgTankLast
		&& !ListenDamageSourceAvailable(ListenDamageSource::Tank)) {
		const int delta = tankDmg - g_ckptDmgTankLast;
		void* tankEnt = nullptr;
		float pos[3]{};
		const int tankId = CheckpointFindAliveTank(&tankEnt, pos);
		if (CfFeedbackWanted()) CfFeedbackEnqueue(1, tankId > 0 ? CfFeedbackSiTarget(tankId) : 1500000000, delta, 1, 0, 1);
		if (tankId > 0) {
			if ((g_optClientDmgNum || DamageKillHudNeedsSpecialDamage()))
				ClientUxDmgOnSi(tankEnt, tankId, delta);
			if (bossHitAllowed && (HitModeSiAllowed() || HitModeCiAllowed()))
				HitFeedbackSiHit(pos[0], pos[1], pos[2] + 40.f, tankId);
			if (g_hitDetectLogLeft > 0) {
				--g_hitDetectLogLeft;
				Log("ckpt-tank dmg=%d id=%d total=%d hit_allowed=%d active_only=%d",
					delta, tankId, tankDmg, bossHitAllowed ? 1 : 0, g_optBossHitActiveOnly ? 1 : 0);
			}
		}
	}
	if (witchDmg >= 0 && g_ckptDmgWitchLast >= 0 && witchDmg > g_ckptDmgWitchLast
		&& !ListenDamageSourceAvailable(ListenDamageSource::Witch)) {
		const int delta = witchDmg - g_ckptDmgWitchLast;
		void* witchEnt = nullptr;
		float pos[3]{};
		const int witchId = CheckpointFindWitchTarget(&witchEnt, pos);
		if (CfFeedbackWanted()) CfFeedbackEnqueue(1, CfFeedbackWitchTarget(witchId), delta, 1, 0, 2);
		if (witchId > 0) {
			ClientUxDmgOnWitchEnt(witchId, pos, delta);
			if (bossHitAllowed && (HitModeSiAllowed() || HitModeCiAllowed()))
				HitFeedbackCi("hit", true, false, true, pos[0], pos[1], pos[2] + 40.f);
			if (g_hitDetectLogLeft > 0) {
				--g_hitDetectLogLeft;
				Log("ckpt-witch dmg=%d id=%d total=%d hit_allowed=%d active_only=%d",
					delta, witchId, witchDmg, bossHitAllowed ? 1 : 0, g_optBossHitActiveOnly ? 1 : 0);
			}
		} else {
			// No cached Witch id: place FX at recent local impact or eye. Never scan entlist.
			float posFb[3]{};
			bool havePos = false;
			if (g_haveImpactPos) {
				posFb[0] = g_lastImpactPos[0];
				posFb[1] = g_lastImpactPos[1];
				posFb[2] = g_lastImpactPos[2];
				havePos = true;
			} else if (LocalEyePos(posFb)) {
				posFb[2] += 8.f;
				havePos = true;
			}
			if (havePos) {
				ClientUxDmgOnWitchEnt(0, posFb, delta);
				if (bossHitAllowed && (HitModeSiAllowed() || HitModeCiAllowed()))
					HitFeedbackCi("hit", true, false, true, posFb[0], posFb[1], posFb[2] + 40.f);
			}
		}
	}

	// Chapter/reset can drop totals; resync without firing.
	if (tankDmg >= 0) g_ckptDmgTankLast = tankDmg;
	if (witchDmg >= 0) g_ckptDmgWitchLast = witchDmg;
}
// SI hit, world HP bar and damage numbers share this attributed HP update.
static void OnSiHealthDecreased(void* ent, int objectId, int oldHp, int newHp, bool gun, HpAimCache& aim) {
	if (objectId <= 0 || objectId > 64) return;
	if (!EntReadable(ent) || g_offOrigin < 0 || g_offOrigin > 0x4000) return;
	if (!PtrCommitted((uint8_t*)ent + g_offOrigin)) return;
	// Gun follow-ups still require the cheap cone; a bar lock is not ownership.
	if (gun && !HpAimHitConfirm(ent, 5000.f, 0.93f, aim)) return;
	const DWORD now = GetTickCount();
	const int dmgAmt = oldHp - newHp;
	auto showBar = [&]() {
		if (!g_optClientInfectedHp) return;
		PlayerInfo pi{};
		const int uid = EngPlayerInfo(objectId, &pi) && pi.userid > 0 ? pi.userid : 0;
		LocalPlayNotifySiHp(ent, objectId, newHp, uid);
	};
	const bool locked = g_hpLocalSiEnt == objectId && g_hpLocalSiEntity == ent
		&& g_hpLocalSiGeneration == g_hpEntityGeneration[objectId].load(std::memory_order_relaxed)
		&& g_hpLocalSiUntil && (LONG)(g_hpLocalSiUntil - now) >= 0;
	if (!locked) {
		if (now - g_lastHitFeedbackAt < 70 && !(g_optClientDmgNum || DamageKillHudNeedsSpecialDamage() || CfFeedbackWanted())) return;
		if (!gun && !HpAimHitConfirm(ent, 110.f, 0.90f, aim)) return;
		if (g_optClientInfectedHp)
			LocalPlayMarkLocalSi(objectId, ent, g_hpEntityGeneration[objectId].load(std::memory_order_relaxed));
	}
	WorldNoticeTrackAirborneEntity(ent, objectId);
	showBar(); // Notification alone never renews the lock.
	int zc = 0;
	if (g_offZombieClass >= 0 && g_offZombieClass <= 0x4000) {
		const int* pzc = (const int*)((const uint8_t*)ent + g_offZombieClass);
		if (PtrCommitted(pzc)) zc = *pzc;
	}
	// Tank hit+dmg owned by local m_checkpointDamageToTank when available.
	const bool tankCkpt = (zc == 8 && g_offCheckpointDamageToTank >= 0);
	if (!tankCkpt && !ListenDamageSourceAvailable(zc == 8 ? ListenDamageSource::Tank : ListenDamageSource::Special)) {
		ClientUxDmgOnSi(ent, objectId, dmgAmt, newHp);
		if (HitModeSiAllowed()) {
			const float* o = (const float*)((const uint8_t*)ent + g_offOrigin);
			HitFeedbackSiHit(o[0], o[1], o[2] + 40.f, gun && newHp > 1 ? objectId : 0);
		}
	}
	if (CfFeedbackWanted() && !tankCkpt
		&& !ListenDamageSourceAvailable(zc == 8 ? ListenDamageSource::Tank : ListenDamageSource::Special)
		&& (zc == 8 || (zc >= 1 && zc <= 6)))
		CfFeedbackEnqueue(1, CfFeedbackSiTarget(objectId), 100, 1, 0, zc == 8 ? 1 : zc + 2);
	if (g_hitDetectLogLeft > 0) {
		--g_hitDetectLogLeft;
		Log("si-hit hp id=%d gun=%d locked=%d tankCkpt=%d", objectId, gun ? 1 : 0, locked ? 1 : 0,
			tankCkpt ? 1 : 0);
	}
}

void DrainHpDropQueue() {
	HpDropJob tmp[kHpDropMax];
	HpAimCache aim{};
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	int n = g_hpDropN;
	if (n <= 0) {
		g_hpDropsPending.store(false, std::memory_order_release);
		LeaveCriticalSection(&g_fxHpCs);
		return;
	}
	if (n > kHpDropMax)
		n = kHpDropMax;
	memcpy(tmp, g_hpDrops, sizeof(HpDropJob) * (size_t)n);
	g_hpDropN = 0;
	g_hpDropsPending.store(false, std::memory_order_release);
	LeaveCriticalSection(&g_fxHpCs);
	if (!g_engine || !EngInGame() || !SkeetoFeaturesOn() || !FeedbackLocalSurvivorActive())
		return;
	for (int i = 0; i < n; ++i) {
		const HpDropJob& j = tmp[i];
		if (j.epoch != g_feedbackQueueEpoch.load(std::memory_order_relaxed)) break;
		if ((DWORD)(GetTickCount() - j.sampledAt) > 400u) continue;
		if (j.localEnt != g_dbgLocalEnt.load(std::memory_order_relaxed)) continue;
		if (j.generation != g_hpEntityGeneration[j.objectId].load(std::memory_order_relaxed)) continue;
		if (j.hpSpawn != g_hpLifeSpawn[j.objectId].load(std::memory_order_acquire)) continue;
		void* e = EntGet(j.objectId);
		// Compare with the recv object captured at enqueue, not a second identical
		// lookup at drain. Pointer equality alone cannot prove a spawn serial.
		if (e != j.entity || !EntReadable(e)) continue;
		if (j.team >= 0 && g_offTeam >= 0 && g_offTeam <= 0x4000) {
			int* pt = (int*)((uint8_t*)e + g_offTeam);
			if (!PtrCommitted(pt) || *pt != j.team) continue;
		}
		if (HitModeSiAllowed() || g_optClientInfectedHp || (g_optClientDmgNum || DamageKillHudNeedsSpecialDamage()) || WorldNoticeAirborneTrackingWanted())
			OnSiHealthDecreased(e, j.objectId, j.oldHp, j.newHp, j.gun != 0, aim);
	}
}
struct FeedbackMeleeSample {
	int localEnt = 0;
	int weaponHandle = 0;
	int weaponKind = TW_None;
	bool prevLmb = false;
};
static FeedbackMeleeSample g_feedbackMeleeSample;

// Only an active survivor's melee swing / held chainsaw opens the window.
// Classify on full weapon-handle changes (including serial), never scan slots.
void SiHealthSampleMeleeWindow() {
	// fable5/1.4.6: entity Sample must not run on the Sleep worker.
	if (g_paintTid && GetCurrentThreadId() != g_paintTid)
		return;
	const bool needMeleeWindow = NeedHealthProxyWorkLocal() || g_optClientInfectedHp || (g_optClientDmgNum || DamageKillHudNeedsSpecialDamage());
	if (!needMeleeWindow || !SkeetoFeaturesOn() || !FeedbackLocalSurvivorActive()) {
		if (g_feedbackMeleeSample.localEnt || g_hpLocalSiEnt || g_meleeAttackUntil.load(std::memory_order_relaxed)) {
			g_meleeAttackUntil = 0;
			g_hpLocalSiEnt = 0;
			g_hpLocalSiEntity = nullptr;
			g_hpLocalSiUntil = 0;
			g_feedbackMeleeSample = FeedbackMeleeSample{};
		}
		return;
	}
	const bool lmb = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
	const DWORD meleeUntil = g_meleeAttackUntil.load(std::memory_order_relaxed);
	if (meleeUntil && (LONG)(GetTickCount() - meleeUntil) > 0) g_meleeAttackUntil = 0;
	if (!lmb && !g_meleeAttackUntil.load(std::memory_order_relaxed)) {
		g_feedbackMeleeSample.prevLmb = false;
		return; // Idle input needs no entity or weapon query.
	}
	const int local = g_dbgLocalEnt.load(std::memory_order_relaxed);
	int handle = 0;
	EntRead(EntGet(local), g_offActiveWeapon, &handle);
	if (local != g_feedbackMeleeSample.localEnt || handle != g_feedbackMeleeSample.weaponHandle) {
		g_meleeAttackUntil = 0;
		g_feedbackMeleeSample.localEnt = local;
		g_feedbackMeleeSample.weaponHandle = handle;
		const int weapon = EntIndexFromHandle(handle);
		g_feedbackMeleeSample.weaponKind = weapon > 0
			? TeamHudWepKind(EntNetClassName(weapon)) : TW_None;
	}
	const int kind = g_feedbackMeleeSample.weaponKind;
	if (g_paintGameUiVisible.load(std::memory_order_relaxed) || (g_menuVisible && !g_menuParked)) {
		g_meleeAttackUntil = 0;
	} else if (lmb && (kind == TW_Saw || (kind == TW_Melee && !g_feedbackMeleeSample.prevLmb))) {
		g_meleeAttackUntil = GetTickCount() + 400;
	}
	g_feedbackMeleeSample.prevLmb = lmb;
}

void SiHealthResetCombatCache() {
	g_meleeAttackUntil = 0;
	g_lastLocalGunImpactAt = 0;
	g_hpLocalSiEnt = 0;
	g_hpLocalSiEntity = nullptr;
	g_hpLocalSiUntil = 0;
	g_feedbackMeleeSample = FeedbackMeleeSample{};
	memset(g_lastHealth, 0, sizeof(g_lastHealth));
	memset(g_healthInit, 0, sizeof(g_healthInit));
	memset(g_localAirHitAt, 0, sizeof(g_localAirHitAt));
	g_hitDetectArmed = false;
	g_hitDetectEnableAt = GetTickCount() + 4000;
	g_suppressCommonHitUntil = 0;
	g_pendingCommonHit = false;
	g_pendingCommonHitAt = 0;
	HitFeedbackClearDeferredCiImpacts();
	HitFeedbackResetStyleStreaks();
	Log("recv-hit arm in 4s (hooks=%d orig=%p)", g_healthProxyHooks, (void*)g_origHealthProxy);
}
bool LocalPlayEntIsDead(void* ent) {
	if (!ent) return true;
	if (g_offLifeState >= 0 && g_offLifeState <= 0x4000) {
		// m_lifeState: 0=alive, 1=dying, 2=dead (byte on L4D2)
		if (*(uint8_t*)((uint8_t*)ent + g_offLifeState) != 0) return true;
	}
	if (g_offHealth >= 0 && g_offHealth <= 0x4000) {
		const int hp = *(int*)((uint8_t*)ent + g_offHealth);
		if (hp <= 0) return true;
	}
	return false;
}

static bool LocalPlayHpEntIsDead(void* ent) {
	if (LocalPlayEntIsDead(ent)) return true;
	// Tank's dying animation uses incapacitated HP before final player_death.
	return g_offZombieClass >= 0 && g_offZombieClass <= 0x4000
		&& *(int*)((uint8_t*)ent + g_offZombieClass) == 8
		&& g_offIsIncapacitated >= 0 && g_offIsIncapacitated <= 0x4000
		&& *(uint8_t*)((uint8_t*)ent + g_offIsIncapacitated) != 0;
}

float LocalPlayHeadLift(int zc) {
	switch (zc) {
	case 1: return 68.f;
	case 2: return 58.f;
	case 3: return 44.f;
	case 4: return 54.f;
	case 5: return 34.f;
	case 6: return 70.f;
	case 8: return 82.f;
	default: return 60.f;
	}
}

static void LocalPlayResolveClientProps() {
	if (g_offMaxHealth >= 0 && g_offSurvivorCharacter >= 0)
		return;
	void* bc = GetIface("client.dll", "VClient016");
	if (!bc) return;
	using Fn = ClientClass*(__thiscall*)(void*);
	auto getCc = (Fn)VGet(bc, 7);
	if (!getCc || !IsExec((void*)getCc)) return;
	for (auto* cc = getCc(bc); cc; cc = cc->next) {
		if (!cc->name || !cc->table) continue;
		if (!strcmp(cc->name, "CTerrorPlayer")) {
			if (g_offMaxHealth < 0) g_offMaxHealth = FindOffset(cc->table, "m_iMaxHealth");
			if (g_offSurvivorCharacter < 0)
				g_offSurvivorCharacter = FindOffset(cc->table, "m_survivorCharacter");
		}
	}
}

static void LocalPlayBuildGauge(int nowHp, int maxHp, const wchar_t* name) {
	if (maxHp < 1) maxHp = 1;
	if (nowHp < 0) nowHp = 0;
	g_hpTrackNow = nowHp;
	g_hpTrackMax = maxHp;
	g_hpTrackUntil = GetTickCount() + 3500;
	wcsncpy(g_hpTrackName, name ? name : UiText(UiId::Text_b1024cf3, L"特感"), 31);
	g_hpTrackName[31] = 0;
}

static void LocalPlayClearHpTrack() {
	g_hpTrackUntil = 0;
	g_hpTrackEnt = 0;
	g_hpTrackUid = 0;
	g_hpTrackEntity = nullptr;
	g_hpTrackSpawn = 0;
	g_hpTrackNow = 0;
}

static void LocalPlayMarkLocalSi(int ent, void* entity, unsigned generation) {
	if (ent <= 0) return;
	g_hpLocalSiEnt = ent;
	g_hpLocalSiEntity = entity;
	g_hpLocalSiGeneration = generation;
	g_hpLocalSiUntil = GetTickCount() + 400;
}

static void LocalPlayMarkSiDead(int uid, int ent) {
	if (ent < 1 || ent > 64) return;
	if (uid > 0 && g_hpLifeUid[ent].load(std::memory_order_relaxed) != uid) return;
	g_hpLifeDead[ent].store(true, std::memory_order_release);
	if (ent == g_hpTrackEnt) LocalPlayClearHpTrack();
}

static void LocalPlayNotifySiHp(void* ent, int objectId, int newHp, int userid) {
	if (!g_optClientInfectedHp) return;
	if (!ent || objectId < 1 || objectId > 64) return;
	LocalPlayResolveClientProps();
	if (newHp < 0) newHp = 0;
	if (newHp > kSiHpLimit || userid <= 0) return;
	const int oldUid = g_hpLifeUid[objectId].load(std::memory_order_relaxed);
	if (oldUid != userid) {
		g_hpLifeDead[objectId].store(false, std::memory_order_relaxed);
		g_hpLifeUid[objectId].store(userid, std::memory_order_release);
	}
	const unsigned spawn = g_hpLifeSpawn[objectId].load(std::memory_order_acquire);
	if (oldUid != userid || g_hpEntity[objectId] != ent || g_hpSeenSpawn[objectId] != spawn) {
		g_hpEntity[objectId] = ent;
		g_hpSeenSpawn[objectId] = spawn;
		g_hpMax[objectId] = 0;
		g_hpZc[objectId] = 0;
		if (g_hpTrackEnt == objectId) LocalPlayClearHpTrack();
	}
	// A corpse health reset is not a new life. Only spawn/user identity clears death.
	if (g_hpLifeDead[objectId].load(std::memory_order_acquire)) return;
	if (newHp <= 0 || LocalPlayHpEntIsDead(ent)) {
		LocalPlayMarkSiDead(userid, objectId);
		return;
	}
	// Several queued drops may be older than this Paint's snapshot. Never let an
	// older, larger sample refill the gauge or falsely latch a living SI as dead.
	if (g_offHealth >= 0 && g_offHealth <= 0x4000) {
		const int currentHp = *(int*)((uint8_t*)ent + g_offHealth);
		if (currentHp > 0 && currentHp <= kSiHpLimit && currentHp < newHp) newHp = currentHp;
	}
	// Apply the refill guard before BuildGauge can overwrite the previous value.
	// A positive increase alone may be a server heal; it is not proof of death.
	if (g_hpTrackEnt == objectId && g_hpTrackNow > 0 && newHp > g_hpTrackNow) {
		LocalPlayClearHpTrack();
		return;
	}
	const int zc = (g_offZombieClass >= 0) ? *(int*)((uint8_t*)ent + g_offZombieClass) : 0;
	if (g_hpZc[objectId] != zc) {
		g_hpZc[objectId] = zc;
		g_hpMax[objectId] = 0;
	}
	int entMax = (g_offMaxHealth >= 0) ? *(int*)((uint8_t*)ent + g_offMaxHealth) : 0;
	if (entMax < 1 || entMax > kSiHpLimit) entMax = 0;
	if (entMax >= 1)
		g_hpMax[objectId] = entMax;
	else if (newHp > g_hpMax[objectId])
		g_hpMax[objectId] = newHp;
	if (g_hpMax[objectId] < 1)
		g_hpMax[objectId] = newHp > 0 ? newHp : 1;
	if (newHp > g_hpMax[objectId])
		g_hpMax[objectId] = newHp;
	static constexpr UiTextList<9> kZcName = {{
		{UiId::Text_b1024cf3, L"特感"},
		{UiId::Count, L"Smoker"},
		{UiId::Count, L"Boomer"},
		{UiId::Count, L"Hunter"},
		{UiId::Count, L"Spitter"},
		{UiId::Count, L"Jockey"},
		{UiId::Count, L"Charger"},
		{UiId::Count, L"Witch"},
		{UiId::Count, L"Tank"}
	}};
	const wchar_t* name = (zc >= 0 && zc <= 8) ? kZcName[zc] : UiText(UiId::Text_b1024cf3, L"特感");
	g_hpTrackEnt = objectId;
	g_hpTrackUid = userid;
	g_hpTrackEntity = ent;
	g_hpTrackSpawn = spawn;
	g_hpTrackZc = zc;
	LocalPlayBuildGauge(newHp, g_hpMax[objectId], name);
}
void SiHealthOnHpLifeEvent(void* ev, bool spawn) {
	if (!g_optClientInfectedHp || !ev) return;
	const int uid = EvInt(ev, "userid");
	if (uid <= 0) return;
	if (!spawn) {
		const int ent = EvInt(ev, "entityid");
		if (ent >= 1 && ent <= 64) {
			int empty = 0;
			g_hpLifeUid[ent].compare_exchange_strong(empty, uid, std::memory_order_release);
		}
	}
	for (int i = 1; i <= 64; ++i) {
		if (g_hpLifeUid[i].load(std::memory_order_relaxed) != uid) continue;
		g_hpLifeDead[i].store(!spawn, std::memory_order_release);
		if (spawn) g_hpLifeSpawn[i].fetch_add(1, std::memory_order_release);
	}
}

void LocalPlayResetHpLives() {
	memset(g_hpMax, 0, sizeof(g_hpMax));
	memset(g_hpEntity, 0, sizeof(g_hpEntity));
	memset(g_hpSeenSpawn, 0, sizeof(g_hpSeenSpawn));
	for (int i = 1; i <= 64; ++i) {
		g_hpLifeUid[i].store(0, std::memory_order_relaxed);
		g_hpLifeSpawn[i].store(0, std::memory_order_relaxed);
		g_hpLifeDead[i].store(false, std::memory_order_relaxed);
	}
	memset(g_hpZc, 0, sizeof(g_hpZc));
	LocalPlayClearHpTrack();
	g_hpLocalSiEnt = 0;
	g_hpLocalSiEntity = nullptr;
	g_hpLocalSiGeneration = 0;
	g_hpLocalSiUntil = 0;
}
void SiHealthInfectedHpPaint() {
	if (!g_optClientInfectedHp && !(g_hpTipUntil && g_hpTipLine[0])) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!g_engine || !EngInGame()) return;
	if (!MenuEnsureSurf()) return;
	SurfEnsureHudFont();
	if (!g_hudFont) return;

	int sw = 0, sh = 0;
	using SzFn = void(__thiscall*)(void*, int*, int*);
	static SzFn s_getSz = nullptr;
	if (!s_getSz) {
		s_getSz = (SzFn)VGet(g_surf, 35);
		if (!s_getSz || !IsExec((void*)s_getSz)) {
			s_getSz = nullptr;
			return;
		}
	}
	s_getSz(g_surf, &sw, &sh);
	if (sw < 80 || sh < 80) return;

	if (g_hpTipUntil && GetTickCount() <= g_hpTipUntil && g_hpTipLine[0]) {
		const int tw = SurfTextWFont(g_hudFont, g_hpTipLine);
		if (tw > 0 && tw < sw)
			SurfTextAt(g_hudFont, (sw - tw) / 2, 56, RGB(180, 255, 180), g_hpTipLine);
	}

	if (!g_optClientInfectedHp) return;
	if (!g_hpTrackUntil || GetTickCount() > g_hpTrackUntil) {
		if (g_hpTrackUntil && GetTickCount() > g_hpTrackUntil)
			LocalPlayClearHpTrack();
		return;
	}

	float world[3]{};
	bool have = false;
	if (g_hpTrackEnt >= 1 && g_hpTrackEnt <= 64 && g_offOrigin >= 0 && g_offOrigin <= 0x4000) {
		void* e = EntGet(g_hpTrackEnt);
		if (!EntReadable(e) || e != g_hpTrackEntity
			|| g_hpLifeUid[g_hpTrackEnt].load(std::memory_order_relaxed) != g_hpTrackUid
			|| g_hpLifeSpawn[g_hpTrackEnt].load(std::memory_order_acquire) != g_hpTrackSpawn) {
			LocalPlayClearHpTrack();
			return;
		}
		if (g_hpLifeDead[g_hpTrackEnt].load(std::memory_order_acquire)) {
			LocalPlayClearHpTrack();
			return;
		}
		PlayerInfo pi{};
		if (!EngPlayerInfo(g_hpTrackEnt, &pi) || pi.userid != g_hpTrackUid) {
			LocalPlayClearHpTrack();
			return;
		}
		if (g_offTeam >= 0 && *(int*)((uint8_t*)e + g_offTeam) != 3) {
			LocalPlayClearHpTrack();
			return;
		}
		if (LocalPlayHpEntIsDead(e)) {
			LocalPlayMarkSiDead(g_hpTrackUid, g_hpTrackEnt);
			return;
		}
		if (g_offHealth >= 0) {
			int hp = *(int*)((uint8_t*)e + g_offHealth);
			if (hp >= 0 && hp <= kSiHpLimit) {
				// Never refill this sample; only explicit death state latches the life.
				if (g_hpTrackNow > 0 && hp > g_hpTrackNow) {
					LocalPlayClearHpTrack();
					return;
				}
				g_hpTrackNow = hp;
			}
			if (hp <= 0) { LocalPlayMarkSiDead(g_hpTrackUid, g_hpTrackEnt); return; }
		}
		float* o = (float*)((uint8_t*)e + g_offOrigin);
		world[0] = o[0]; world[1] = o[1]; world[2] = o[2];
		float lift = LocalPlayHeadLift(g_hpTrackZc);
		if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000) {
			float* vo = (float*)((uint8_t*)e + g_offViewOffset);
			if (vo[2] > 20.f && vo[2] < 120.f)
				lift = vo[2] + 2.f;
		}
		// Tank is much taller than the regular SI view offset suggests. Apply the
		// extra clearance only to this HP bar, without moving stagger/world notices.
		if (g_hpTrackZc == 8) lift += 18.f;
		else if (g_hpTrackZc == 6) lift += 8.f;
		world[2] += lift;
		have = true;
	}
	if (!have) return;

	float sx = 0.f, sy = 0.f;
	if (!LocalPlayWorldToScreen(world, &sx, &sy, sw, sh)) return;

	const int barW = 78;
	const int barH = 7;
	const int x0 = (int)(sx - barW * 0.5f);
	const int y0 = (int)(sy - 14.f);
	if (x0 < -40 || y0 < -40 || x0 > sw || y0 > sh) return;

	int maxHp = g_hpTrackMax > 0 ? g_hpTrackMax : 1;
	int nowHp = g_hpTrackNow;
	if (nowHp < 0) nowHp = 0;
	if (nowHp > maxHp) nowHp = maxHp;
	const float t = (float)nowHp / (float)maxHp;
	int fill = (int)(barW * t + 0.5f);
	if (fill < 0) fill = 0;
	if (fill > barW) fill = barW;

	int fr = 70, fg = 210, fb = 90;
	if (t <= 0.25f) { fr = 230; fg = 55; fb = 55; }
	else if (t <= 0.5f) { fr = 240; fg = 190; fb = 50; }

	SurfColor(0, 0, 0, 160);
	SurfFill(x0 - 2, y0 - 2, x0 + barW + 2, y0 + barH + 2);
	SurfColor(35, 35, 35, 220);
	SurfFill(x0, y0, x0 + barW, y0 + barH);
	if (fill > 0) {
		SurfColor(fr, fg, fb, 235);
		SurfFill(x0, y0, x0 + fill, y0 + barH);
	}
	SurfColor(255, 255, 255, 40);
	SurfFill(x0, y0, x0 + barW, y0 + 1);

	if (!g_optClientInfectedHpCompact) {
		wchar_t label[64]{};
		swprintf_s(label, 64, L"%s  %d/%d", g_hpTrackName, nowHp, maxHp);
		const int tw = SurfTextWFont(g_hudFont, label);
		const int tx = (int)(sx - tw * 0.5f);
		const int ty = y0 - (g_hudFontTall > 0 ? g_hudFontTall + 2 : 14);
		SurfTextAt(g_hudFont, tx, ty, RGB(255, 245, 220), label);
	}
}
