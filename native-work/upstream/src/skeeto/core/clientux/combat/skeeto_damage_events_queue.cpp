#include "clientux/combat/skeeto_damage_events_queue.h"
#include "clientux/combat/skeeto_cf_feedback_runtime.h"
#include "clientux/combat/skeeto_damage_events_queue_bus_externs.h"
#include "clientux/combat/skeeto_damage_events.h"
#include "clientux/combat/skeeto_hit_feedback_runtime_externs.h"
#include "clientux/combat/skeeto_hit_feedback.h"
#include "view/skeeto_cf_xhair.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "clientux/combat/skeeto_damage_kill_hud.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include "clientux/combat/skeeto_si_health.h"
#include "clientux/system/skeeto_netvars.h"
#include "hud/satellite/skeeto_hud.h"
#include "settings/skeeto_chapstats_settings.h"
#include "chapstats/skeeto_chapstats_events.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_memread.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstring>

struct DamageEventRecord {
    DWORD sampledAt;
    unsigned epoch;
    int victimUserId;
    int attackerEntId;
    int damage;
    bool siDeath = false;
};
struct ListenDamageEvent {
    DWORD sampledAt;
    unsigned epoch;
    int victim; // userid for players, edict index for common infected and witches
    int attackerUserId;
    int damage;
    int hp = -1;
    int hitgroup = 0;
    bool infected = false;
    bool spawn = false;
    bool burn = false;
};
static DamageEventRecord g_damageEvents[kDamageEventQueueMax]{};
int g_damageEventCount = 0;
std::atomic_bool g_damageEventsPending{false};
static bool FeedbackFriendlyDamageEventAllowed(int localEnt,int localTeam,int victimEnt,int victimTeam,int attackerEnt,int damage){
 return localTeam==2&&attackerEnt==localEnt&&skeeto_damage::IsFriendlyFireDamage(victimEnt,victimTeam,attackerEnt,localTeam,damage);
}
static bool DamageEventQueueWanted(){return g_optFf||g_optWorldFriendlyFire||g_optWorldFriendlyFireDmgNum||g_optDamageSourceHud||g_optFriendlyFireHud||g_optFriendlyFireReverseCompat||g_chapStatsSettings.enabled;}
bool DamageEventQueuePending(){return g_damageEventsPending.load(std::memory_order_acquire);}
static void PushDamageEvent(DamageEventRecord r) {
    FxHpCsEnsure();
    EnterCriticalSection(&g_fxHpCs);
    if (g_damageEventCount < kDamageEventQueueMax) {
        r.epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
        g_damageEvents[g_damageEventCount++] = r;
        g_damageEventsPending.store(true, std::memory_order_release);
    }
    LeaveCriticalSection(&g_fxHpCs);
}

static ListenDamageEvent g_listenEvents[kDamageEventQueueMax]{};
static int g_listenEventCount = 0;
static bool g_listenOverflow = false;
static std::atomic_bool g_listenPending{false};

bool ListenDamageEventsPending() { return g_listenPending.load(std::memory_order_acquire); }

static void PushListenDamage(ListenDamageEvent r) {
    FxHpCsEnsure();
    EnterCriticalSection(&g_fxHpCs);
    r.epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
    if (g_listenEventCount < kDamageEventQueueMax) g_listenEvents[g_listenEventCount++] = r;
    else g_listenOverflow = true;
    g_listenPending.store(true, std::memory_order_release);
    LeaveCriticalSection(&g_fxHpCs);
}

void EnqueueListenBossSpawn(void* ev, bool tank) {
    if (!ListenIsHost() || (!tank && !BossDmgBoardListenWanted())) return;
    ListenDamageEvent r{};
    r.sampledAt = GetTickCount();
    r.victim = EvInt(ev, tank ? "userid" : "witchid", 0);
    if (r.victim <= 0) return;
    r.spawn = true;
    r.infected = !tank;
    PushListenDamage(r);
}

bool ListenDamageWanted() {
    return ListenIsHost() && SkeetoFeaturesOn() && !g_optPauseSampling
        && (HitModeCiAllowed() || HitModeSiAllowed() || g_optClientDmgNum
            || DamageKillHudNeedsCommonImpact() || DamageKillHudNeedsSpecialDamage()
            || BossDmgBoardListenWanted() || CfFeedbackWanted() || CfXhairWanted());
}

void EnqueueListenDamageEvent(void* ev, bool infected) {
    if (!ListenIsHost() || !ev) return;
    ListenDamageEvent r{};
    r.sampledAt = GetTickCount();
    r.victim = EvInt(ev, infected ? "entityid" : "userid", 0);
    r.attackerUserId = EvInt(ev, "attacker", 0);
    r.damage = EvInt(ev, infected ? "amount" : "dmg_health", 0);
    if (r.victim <= 0 || (infected && r.attackerUserId <= 0) || r.damage <= 0) return;
    r.infected = infected;
    r.hp = infected ? -1 : EvInt(ev, "health", -1);
    r.hitgroup = EvInt(ev, "hitgroup", 0);
    if (CfFeedbackWanted()) r.burn = (EvInt(ev, "type", 0) & (1 << 3)) != 0; // DMG_BURN
    PushListenDamage(r);
}

void EnqueueDamageEvent(void* ev, bool siDeath){
 if(g_optPauseSampling||(siDeath ? !g_optClientDmgNum : !DamageEventQueueWanted())||!ev)return;DamageEventRecord r{};r.sampledAt=GetTickCount();
 r.victimUserId=EvInt(ev,"userid",0);r.attackerEntId=EvInt(ev,"attackerentid",0);r.damage=EvInt(ev,"dmg_health",0);
 r.siDeath=siDeath;
 if(r.victimUserId<=0||(!siDeath&&(r.attackerEntId<0||r.attackerEntId>=2048||r.damage<=0)))return;
 PushDamageEvent(r);
}


static bool DamageEventReadTeam(int ent, int* team) {
	if (!team || ent <= 0 || ent > 64 || g_offTeam < 0 || g_offTeam > 0x4000) return false;
	void* player = EntGet(ent);
	if (!EntReadable(player)) return false;
	int* field = (int*)((uint8_t*)player + g_offTeam);
	if (!PtrCommitted(field)) return false;
	*team = *field;
	return true;
}

struct ReverseFfProbe {
	bool live = false;
	DWORD at = 0;
	unsigned epoch = 0;
	int attackerEnt = 0;
	int victimEnt = 0;
	int attackerUserId = 0;
	int victimUserId = 0;
	PlayerInfo attacker{};
	PlayerInfo victim{};
};
static ReverseFfProbe g_reverseFfProbe{};

static void ReverseFfClearProbe() { g_reverseFfProbe = {}; }

static bool ReverseFfProbeFresh(DWORD now) {
	return g_reverseFfProbe.live
		&& g_reverseFfProbe.epoch == g_feedbackQueueEpoch.load(std::memory_order_relaxed)
		&& (DWORD)(now - g_reverseFfProbe.at) <= skeeto_damage::kReverseFfProbeWindowMs;
}

static void DispatchFriendlyFireConsumers(int localEnt, int localTeam,
	const PlayerInfo& attackerInfo, int attackerEnt, int attackerTeam, int attackerUserId,
	const PlayerInfo& victimInfo, int victimEnt, int victimTeam, int damage) {
	if (g_chapStatsSettings.enabled) {
		if (attackerUserId > 0) ChapStatsBumpDamage(attackerUserId, damage);
		if (victimInfo.userid > 0) ChapStatsBumpTakenDamage(victimInfo.userid, damage);
	}
	if (g_optWorldFriendlyFire && victimEnt == localEnt)
		WorldNoticeSetFriendlyFire(attackerEnt);
	if (g_optFf && attackerEnt == localEnt
		&& FeedbackLocalSurvivorActive()
		&& FeedbackFriendlyDamageEventAllowed(localEnt, localTeam, victimEnt,
			victimTeam, attackerEnt, damage)) {
		float wx = 0.f, wy = 0.f, wz = 0.f;
		void* victim = EntGet(victimEnt);
		if (EntReadable(victim) && g_offOrigin >= 0 && g_offOrigin <= 0x4000
			&& PtrCommitted((uint8_t*)victim + g_offOrigin)) {
			const float* origin = (const float*)((uint8_t*)victim + g_offOrigin);
			if (std::isfinite(origin[0]) && std::isfinite(origin[1]) && std::isfinite(origin[2])) {
				wx = origin[0]; wy = origin[1]; wz = origin[2] + 40.f;
			}
		}
		HitFeedbackFf(damage, wx, wy, wz);
		if (g_hitDetectLogLeft > 0) {
			--g_hitDetectLogLeft;
			Log("ff-event attacker=%d victim=%d/%d damage=%d",
				localEnt, victimInfo.userid, victimEnt, damage);
		}
	}
	if (localEnt <= 0 || victimEnt == localEnt) return;
	const bool localAttacker = attackerEnt == localEnt;
	const bool ownHit = localAttacker && (g_optWorldFriendlyFireDmgNum || g_optFriendlyFireHud)
		&& FeedbackLocalSurvivorActive();
	if (g_optWorldFriendlyFireDmgNum && ownHit)
		ClientUxDmgOnFriendlyFire(victimEnt, damage);
	if (g_optFriendlyFireHud && (g_friendlyFireHudAll || ownHit))
		FriendlyFireHudOnEvent(attackerInfo, victimInfo, localAttacker, damage);
}

static void ReverseFfFlushProbe(DWORD now, int localEnt, int localTeam, bool force) {
	if (!g_reverseFfProbe.live) return;
	if (!force && ReverseFfProbeFresh(now)) return;
	const ReverseFfProbe probe = g_reverseFfProbe;
	ReverseFfClearProbe();
	if (probe.epoch != g_feedbackQueueEpoch.load(std::memory_order_relaxed)) return;
	int attackerTeam = 2, victimTeam = 2;
	DamageEventReadTeam(probe.attackerEnt, &attackerTeam);
	DamageEventReadTeam(probe.victimEnt, &victimTeam);
	if (!skeeto_damage::IsFriendlyFireDamage(probe.victimEnt, victimTeam,
		probe.attackerEnt, attackerTeam, 1)) return;
	DispatchFriendlyFireConsumers(localEnt, localTeam, probe.attacker, probe.attackerEnt,
		attackerTeam, probe.attackerUserId, probe.victim, probe.victimEnt, victimTeam, 1);
}

// A valid event establishes coverage for this category for the current map/round.
static unsigned g_listenSourceEpoch = 0;
static unsigned g_listenSources = 0;
static unsigned ListenDamageSourceBit(ListenDamageSource source) {
    return 1u << static_cast<unsigned>(source);
}
static void MarkListenDamageSource(ListenDamageSource source, unsigned epoch) {
    if (g_listenSourceEpoch != epoch) {
        g_listenSourceEpoch = epoch;
        g_listenSources = 0;
    }
    g_listenSources |= ListenDamageSourceBit(source);
}
bool ListenDamageSourceAvailable(ListenDamageSource source) {
    return ListenIsHost() && g_listenSourceEpoch == g_feedbackQueueEpoch.load(std::memory_order_relaxed)
        && (g_listenSources & ListenDamageSourceBit(source));
}

struct ListenTankLife {
    int userId = 0;
    unsigned epoch = 0;
    int remaining = -1;
};
static ListenTankLife g_listenTankLife[65]; // Paint owns spawn and damage order.

static void ApplyListenDamage(const ListenDamageEvent& event, int local, DWORD now) {
    if (event.spawn) {
        BossDmgBoardListenSpawn(!event.infected, event.victim);
        if (!event.infected) {
            const int index = EngPlayerForUserID(event.victim);
            if (index > 0 && index <= 64) {
                int maxHp = 0;
                EntRead(EntGet(index), g_offMaxHealth, &maxHp);
                g_listenTankLife[index] = {event.victim, event.epoch, maxHp > 0 ? maxHp : -1};
            }
        }
        return;
    }
    const int attacker = event.attackerUserId > 0 ? EngPlayerForUserID(event.attackerUserId) : 0;
    const bool trackBoss = event.attackerUserId > 0 && BossDmgBoardListenWanted();
    const bool localHit = local > 0 && attacker == local && now - event.sampledAt <= 250u;
    if (event.infected) {
        if (trackBoss) BossDmgBoardListenDamage(false, event.victim, attacker, event.attackerUserId, event.damage);
        if (!localHit) return;
    }
    const int index = event.infected ? event.victim : EngPlayerForUserID(event.victim);
    if (index <= 0 || index > (event.infected ? 2047 : 64)) return;
    void* target = EntGet(index);
    int damage = event.damage;
    int health = event.hp;
    bool tank = false;
    int zombieClass = 0;
    if (!event.infected) {
        PlayerInfo info{};
        int team = 0;
        if (!EntRead(target, g_offTeam, &team) || team != 3
            || !EngPlayerInfo(index, &info) || info.userid != event.victim) return;
        tank = EntRead(target, g_offZombieClass, &zombieClass) && zombieClass == 8;
        if (tank) {
            auto& life = g_listenTankLife[index];
            if (life.userId != event.victim || life.epoch != event.epoch)
                life = {event.victim, event.epoch, -1};
            unsigned char incapacitated = 0, lifeState = 0;
            EntRead(target, g_offIsIncapacitated, &incapacitated);
            EntRead(target, g_offLifeState, &lifeState);
            if (health >= 0) MarkListenDamageSource(ListenDamageSource::Tank, event.epoch);
            damage = skeeto_damage::ListenTankCombatDamage(life.remaining, health, damage, incapacitated != 0 || lifeState != 0);
            if (damage <= 0) return;
            health = life.remaining;
        }
    }
    if (tank && trackBoss)
        BossDmgBoardListenDamage(true, event.victim, attacker, event.attackerUserId, damage);
    if (!localHit || !FeedbackLocalSurvivorActive()) return;
    const char* name = event.infected ? EntNetClassName(index) : nullptr;
    if (event.hitgroup > 0 && CfXhairWanted()
        && (event.infected ? IsCommonInfectedClass(name) : zombieClass >= 1 && zombieClass <= 8 && zombieClass != 7))
        CfXhairNoteHit();
    if (CfFeedbackWanted()) {
        // Common score is driven by the replicated kill total, not hurt events.
        if (event.infected && IsWitchClass(name)) {
            CfFeedbackEnqueue(3, CfFeedbackWitchTarget(index), damage, 1, event.burn, 2);
        } else if (!event.infected && (tank || (zombieClass >= 1 && zombieClass <= 6))) {
            CfFeedbackEnqueue(3, CfFeedbackSiTarget(index), damage, 1, event.burn, tank ? 1 : zombieClass + 2);
        }
    }
    float origin[3]{};
    const int offset = event.infected && g_offOriginCommon >= 0 ? g_offOriginCommon : g_offOrigin;
    const bool haveOrigin = EntReadBlock(target, offset, origin, sizeof(origin))
        && std::isfinite(origin[0]) && std::isfinite(origin[1]) && std::isfinite(origin[2]);
    if (event.infected && (!haveOrigin || !IsCommonInfectedClass(name))) {
        // A despawned infected can only refine a CI number already attached to its death event.
        if (!IsWitchClass(name) && DamageKillHudOnCommonDamage(index, nullptr, event.damage, event.hitgroup == 1))
            MarkListenDamageSource(ListenDamageSource::Common, event.epoch);
        return;
    }
    if (!haveOrigin) return;
    if (event.infected) {
        const bool witch = IsWitchClass(name);
        const float point[] = {origin[0], origin[1], origin[2] + 40.f};
        MarkListenDamageSource(witch ? ListenDamageSource::Witch : ListenDamageSource::Common, event.epoch);
        if (witch) {
            g_ckptWitchCachedId = index;
            ClientUxDmgOnWitchEnt(index, origin, event.damage, event.hitgroup);
        } else {
            DamageKillHudOnCommonDamage(index, point, event.damage, event.hitgroup == 1);
        }
        HitFeedbackListenHit(witch, event.hitgroup, point);
    } else {
        if (!tank) MarkListenDamageSource(ListenDamageSource::Special, event.epoch);
        ClientUxDmgOnSi(target, index, damage, health, event.hitgroup);
        if (!tank || HitFeedbackBossActiveAttack(now))
            HitFeedbackSiHit(origin[0], origin[1], origin[2] + 40.f, 0, event.hitgroup);
    }
}

void DrainListenDamageEvents() {
    ListenDamageEvent events[kDamageEventQueueMax];
    FxHpCsEnsure();
    EnterCriticalSection(&g_fxHpCs);
    const int count = g_listenEventCount;
    const bool overflow = g_listenOverflow;
    memcpy(events, g_listenEvents, sizeof(ListenDamageEvent) * count);
    g_listenEventCount = 0;
    g_listenOverflow = false;
    g_listenPending.store(false, std::memory_order_release);
    LeaveCriticalSection(&g_fxHpCs);
    if (!ListenDamageWanted() || !EngInGame() || EngDrawingLoading()) {
        g_listenSources = 0;
        return;
    }
    const int local = EngLocal();
    const DWORD now = GetTickCount();
    const unsigned epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
    for (int i = 0; i < count; ++i) {
        if (events[i].epoch == epoch) ApplyListenDamage(events[i], local, now);
    }
    if (overflow) {
        g_listenSources = 0;
        BossDmgBoardListenInvalidate();
    }
}

void DrainDamageEventQueue(bool allowChapterSettle) {
	if (!allowChapterSettle && g_engine && SkeetoFeaturesOn()
		&& (!EngInGame() || EngDrawingLoading())) return;
	DamageEventRecord events[kDamageEventQueueMax]{};
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	int count = g_damageEventCount;
	if (count > kDamageEventQueueMax) count = kDamageEventQueueMax;
	if (count > 0)
		memcpy(events, g_damageEvents, sizeof(DamageEventRecord) * (size_t)count);
	g_damageEventCount = 0;
	g_damageEventsPending.store(false, std::memory_order_release);
	LeaveCriticalSection(&g_fxHpCs);
	if (!g_engine || !SkeetoFeaturesOn()) {
		if (!g_optFriendlyFireReverseCompat) ReverseFfClearProbe();
		return;
	}
	const DWORD now = GetTickCount();
	const int localEnt = EngLocal();
	int localTeam = -1;
	DamageEventReadTeam(localEnt, &localTeam);
	const bool reverseCompat = g_optFriendlyFireReverseCompat;
	if (!reverseCompat) ReverseFfClearProbe();
	else ReverseFfFlushProbe(now, localEnt, localTeam, false);
	if (count <= 0) return;
	for (int i = 0; i < count; ++i) {
		const DamageEventRecord& event = events[i];
		if (event.epoch != g_feedbackQueueEpoch.load(std::memory_order_relaxed)) continue;
		if ((DWORD)(now - event.sampledAt) > 5000u) continue;
		const int victimEnt = EngPlayerForUserID(event.victimUserId);
		if (victimEnt <= 0 || victimEnt > 64) continue;
		PlayerInfo victimInfo{};
		if (!EngPlayerInfo(victimEnt, &victimInfo) || victimInfo.userid != event.victimUserId) continue;
		int victimTeam = -1;
		if (event.siDeath) {
			if (g_optClientDmgNum) ClientUxDmgConfirmDeath(victimEnt);
			continue;
		}
		DamageEventReadTeam(victimEnt, &victimTeam);

		const int attackerEnt = event.attackerEntId;
		int attackerTeam = -1, attackerUserId = 0;
		PlayerInfo attackerInfo{};
		if (attackerEnt > 0 && attackerEnt <= 64
			&& EngPlayerInfo(attackerEnt, &attackerInfo) && attackerInfo.userid > 0) {
			attackerUserId = attackerInfo.userid;
			DamageEventReadTeam(attackerEnt, &attackerTeam);
		}

		if (reverseCompat
			&& skeeto_damage::IsReverseFfVocalizationProbe(victimEnt, victimTeam,
				attackerEnt, attackerTeam, event.damage)) {
			ReverseFfFlushProbe(now, localEnt, localTeam, true);
			g_reverseFfProbe = {
				true, event.sampledAt,
				g_feedbackQueueEpoch.load(std::memory_order_relaxed),
				attackerEnt, victimEnt, attackerUserId, victimInfo.userid,
				attackerInfo, victimInfo
			};
			continue;
		}

		if (reverseCompat
			&& skeeto_damage::IsSurvivorSelfDamage(victimEnt, victimTeam, attackerEnt, event.damage)
			&& ReverseFfProbeFresh(now)
			&& g_reverseFfProbe.attackerEnt == attackerEnt) {
			const ReverseFfProbe probe = g_reverseFfProbe;
			ReverseFfClearProbe();
			int probeVictimTeam = 2;
			DamageEventReadTeam(probe.victimEnt, &probeVictimTeam);
			DispatchFriendlyFireConsumers(localEnt, localTeam, probe.attacker, probe.attackerEnt,
				attackerTeam, probe.attackerUserId, probe.victim, probe.victimEnt,
				probeVictimTeam, event.damage);
			continue;
		}

		if (reverseCompat
			&& skeeto_damage::IsSurvivorSelfDamage(victimEnt, victimTeam, attackerEnt, event.damage))
			continue;

		const bool friendlyFire = skeeto_damage::IsFriendlyFireDamage(
			victimEnt, victimTeam, attackerEnt, attackerTeam, event.damage);
		if (friendlyFire)
			DispatchFriendlyFireConsumers(localEnt, localTeam, attackerInfo, attackerEnt,
				attackerTeam, attackerUserId, victimInfo, victimEnt, victimTeam, event.damage);
		if (g_optDamageSourceHud && skeeto_damage::DamageSourceHudAccepts(
			g_damageSourceHudMode, localEnt, localTeam, victimEnt, victimTeam,
			attackerEnt, attackerTeam, event.damage))
			DamageSourceHudOnEvent(attackerEnt, event.damage);
	}
}



