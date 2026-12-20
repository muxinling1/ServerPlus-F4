#include "clientux/combat/skeeto_damage_kill_hud.h"
#include "clientux/combat/skeeto_hit_feedback.h"
#include "shared/skeeto_animation_clock.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include "clientux/combat/skeeto_damage_events_queue.h"
#include "clientux/combat/skeeto_cf_feedback_runtime.h"
#include "settings/skeeto_clientux_settings.h"
#include "clientux/combat/skeeto_hit_feedback_runtime_externs.h"
#include "view/skeeto_cf_xhair.h"
#include "chapstats/skeeto_checkpoint_stats.h"
#include "clientux/combat/skeeto_hit_feedback_externs.h"
#include "settings/skeeto_hit_feedback_settings.h"
#include "clientux/combat/skeeto_style.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "hud/satellite/skeeto_hud.h"
#include "hud/satellite/skeeto_elim_hud.h"
#include "shared/skeeto_recv_proxy.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "clientux/combat/skeeto_damage_events.h"
#include "settings/skeeto_chapstats_settings.h"
#include "chapstats/skeeto_chapstats_model.h"
#include "clientux/scan/skeeto_clientux_scan.h"
#include "clientux/system/skeeto_no_corpse.h"
#include "shared/skeeto_trace_types.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_memread.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "clientux/system/skeeto_screenfade_externs.h"
#include "chapstats/skeeto_checkpoint_stats.h"
#include "chapstats/skeeto_chapstats_events_host.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstring>

// Phase F-extra wave 5: combat hit/kill feedback runtime (ex bus).
std::atomic<unsigned> g_feedbackQueueEpoch{0};
DWORD g_overlayClearAt = 0;
std::atomic_bool g_overlayBoundaryClearPending{false};

static constexpr DWORD kOverlayClearMs = 240;
static constexpr DWORD kOverlayClearMsHit = 110;
static constexpr DWORD kOverlayClearMsFx = 260;
static std::shared_ptr<const DlcOverlaySequence> g_overlaySequence;
static int g_overlaySequenceCount = 0;
static int g_overlaySequenceIndex = 0;
static DWORD g_overlaySequenceStartAt = 0;
static DWORD g_overlaySequenceStepMs = 0;
DWORD g_lastHitFeedbackAt = 0;
DWORD g_suppressCommonHitUntil = 0;
bool g_pendingCommonHit = false;
DWORD g_pendingCommonHitAt = 0;
static std::atomic_bool g_pendingCiImpactScan{false};
struct CiImpact { float point[3]; DWORD at; };
static constexpr unsigned kCiBatchCapacity = 4;
static CiImpact g_ciImpacts[kCiBatchCapacity]{};
static unsigned g_ciImpactCount = 0; // Protected by g_fxHpCs.
static DWORD g_lastCiTraceAt = 0;
static float g_pendingCiFeedbackPoint[3]{};
static bool g_pendingCiFeedbackHasPoint = false;

static void ClearCiImpactsLocked() {
	g_ciImpactCount = 0;
	g_pendingCiImpactScan.store(false, std::memory_order_release);
}

void HitFeedbackClearDeferredCiImpacts() {
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	ClearCiImpactsLocked();
	LeaveCriticalSection(&g_fxHpCs);
}

static void QueueCiImpactLocked(const float (&point)[3], DWORD at, bool remote) {
	if (g_ciImpactCount >= (remote ? kCiBatchCapacity : 1u)) return;
	if (remote) {
		// Same point and timestamp would trace the same ray in this batch.
		for (unsigned i = 0; i < g_ciImpactCount; ++i) {
			const auto& queued = g_ciImpacts[i];
			if (queued.at == at && memcmp(queued.point, point, sizeof(point)) == 0) return;
		}
	}
	auto& item = g_ciImpacts[g_ciImpactCount++];
	memcpy(item.point, point, sizeof(item.point));
	item.at = at;
	g_pendingCiImpactScan.store(true, std::memory_order_release);
}
static constexpr DWORD kCiTraceMinIntervalMs = 40;
static constexpr DWORD kHeadImpactMatchMs = 80;
static bool g_pendingCommonHeadHit = false;
static DWORD g_headTraceImpactAt = 0;
static int g_headTraceEntity = 0;

static void ResetHeadHitRuntime() {
	g_pendingCommonHeadHit = false;
	g_headTraceImpactAt = 0;
	g_headTraceEntity = 0;
}

void HitFeedbackSetHeadHitEnabled(bool enabled) {
	g_optHitHead = enabled;
	ResetHeadHitRuntime();
}
float g_lastImpactPos[3]{};
bool g_haveImpactPos = false;
static int g_ciStreak = 0;
static int g_siStreak = 0;
static DWORD g_ciStreakLastKillAt = 0;
static DWORD g_siStreakLastKillAt = 0;
// Consecutive knife kills, tracked independently from the shared kill streak so
// a gun kill before a knife kill does not raise the melee-streak badge.
static int g_ciMeleeStreak = 0;
static int g_siMeleeStreak = 0;
static DWORD g_ciMeleeLastKillAt = 0;
static DWORD g_siMeleeLastKillAt = 0;
static int g_commonHitLogLeft = 40;

extern int g_ckptWitchCachedId;
extern int g_ckptTankCachedId;
extern DWORD g_meleeKillAt;
extern int g_meleeKillUid;
extern bool g_optClientInfectedHp;
extern bool g_optClientDmgNum;

struct FeedbackVoiceStreak {
	char source[48]{};
	int count = 0;
	DWORD lastKillAt = 0;
	int meleeCount = 0;
	DWORD meleeLastKillAt = 0;
};
static FeedbackVoiceStreak g_ciVoiceStreak, g_siVoiceStreak;
static void FeedbackAdvanceStreak(const DlcStyle* style, int* streak, DWORD* lastKillAt);
static void FeedbackAdvanceMeleeStreak(const DlcStyle* style, int* streak, DWORD* lastKillAt);
static bool FeedbackResolveKill(const char* channel, const char* kind, bool headshot, bool melee,
	int streak, int meleeStreak, FeedbackVoiceStreak* voiceStreak, bool useVoice, DlcFx* out);
static void FeedbackSiKill(void* ev);
static void ApplyDlcFx(const DlcFx* fx, bool throttle, float wx, float wy, float wz,
	DWORD defaultOverlayMs = kOverlayClearMs, bool isKill = false, bool overlayAndSound = true);
static void PumpFeedbackOverlaySequence(DWORD now);

static int EntIndexOf(void* ent) {
	if (!ent || !g_entlist) return -1;
	using Fn = const unsigned long*(__thiscall*)(void*);
	auto fn = (Fn)VGet(ent, 2);
	if (fn && IsExec((void*)fn)) {
		const unsigned long* ph = fn(ent);
		if (ph && PtrCommitted(ph)) {
			const int idx = (int)(*ph & 0xFFF);
			if (idx > 0 && idx <= 2048 && EntGet(idx) == ent)
				return idx;
		}
	}
	for (int i = 1; i <= 64; ++i) {
		if (EntGet(i) == ent) return i;
	}
	return -1;
}

void PlayHitSound(const char* relativePath) {
	if (!SkeetoFeaturesOn()) return;
	if (!g_optSound) return;
	if (g_optSfxVol <= 0) return;
	if (!relativePath || !relativePath[0]) return;

	const char* sample = NormSoundSample(relativePath);
	if (!sample[0]) return;

	const float vol = (float)g_optSfxVol / 100.f;
	if (g_optFeedbackInterruptSound) {
		EngEmitLocalSfxBus(sample, vol, SfxEmitBus::InterruptFeedback);
		return;
	}

	// EmitSound (SFX bus, ATTN_NONE) 鈮� old console "play" loudness + volume knob.
	// (EmitAmbientSound was ducked/quiet in L4D2 combat.)
	if (EngEmitLocalSfx(sample, vol))
		return;

	UnlockOverlayCommand();
	char cmd[176]{};
	snprintf(cmd, sizeof(cmd), "playvol %s %.2f", sample, vol);
	EngClientCmd(cmd);
}

bool LocalEyePos(float* outEye) {
	if (!outEye || !g_entlist) return false;
	const int local = EngLocal();
	if (local <= 0) return false;
	void* me = EntGet(local);
	float origin[3], view[3]{0.f, 0.f, 62.f};
	if (!EntReadBlock(me, g_offOrigin, origin, sizeof(origin))) return false;
	if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000
		&& !EntReadBlock(me, g_offViewOffset, view, sizeof(view))) return false;
	// Publish only a complete sample. A failed field read already records its fault.
	for (int i = 0; i < 3; ++i) outEye[i] = origin[i] + view[i];
	return true;
}
// Gun hit:
//   SI > m_iHealth proxy (recv thread; still a residual datacache risk 鈥� see tracker).
//   CI > own server bullet_impact samples > bounded Paint traces, then estimated FX.
// Do not TraceRay/Dispatch from FireGameEvent, FSN, or the Sleep worker.
static void QueueHitFeedback(bool headHit, const float* point) {
	DWORD now = GetTickCount();
	if (now < g_suppressCommonHitUntil)
		return;
	g_pendingCommonHit = true;
	g_pendingCiFeedbackHasPoint = point != nullptr;
	if (point) memcpy(g_pendingCiFeedbackPoint, point, sizeof(g_pendingCiFeedbackPoint));
	if (g_optHitHead) g_pendingCommonHeadHit = headHit;
	g_pendingCommonHitAt = now + 45;
}

static void FlushPendingCommonHit() {
	if (!g_pendingCommonHit) return;
	DWORD now = GetTickCount();
	if (now < g_pendingCommonHitAt) return;
	g_pendingCommonHit = false;
	if (now < g_suppressCommonHitUntil) return;
	if (!HitModeCiAllowed()) return;
	const char* kind = g_optHitHead && g_pendingCommonHeadHit ? "hit_head" : "hit";
	const float* point = g_pendingCiFeedbackHasPoint ? g_pendingCiFeedbackPoint :
		(g_haveImpactPos ? g_lastImpactPos : nullptr);
	if (point)
		HitFeedbackCi(kind, true, false, false, point[0], point[1], point[2]);
	else
		HitFeedbackCi(kind, true, false);
}
static int TraceLocalBulletImpact(const float* impact, TraceResultPod& tr, bool sameBatch = false) {
	if (!impact || !g_trace || !g_entlist || !g_engine || !EngInGame()) return 0;
	if (!sameBatch) {
		const DWORD now = GetTickCount();
		if (now - g_lastCiTraceAt < kCiTraceMinIntervalMs) return 0;
		g_lastCiTraceAt = now;
	}

	float eye[3]{};
	if (!LocalEyePos(eye)) return 0;

	float dx = impact[0] - eye[0], dy = impact[1] - eye[1], dz = impact[2] - eye[2];
	float len2 = dx * dx + dy * dy + dz * dz;
	if (len2 < 1.f) return 0;
	float inv = 2.f / sqrtf(len2);
	float endx = impact[0] + dx * inv, endy = impact[1] + dy * inv, endz = impact[2] + dz * inv;

	float end[3] = { endx, endy, endz };
	int local = EngLocal();
	void* skip = (local > 0) ? EntGet(local) : nullptr;
	if (!EngTraceLine(eye, end, kMaskShot, skip, &tr))
		return 0;

	if (!tr.ent) return 0;
	int idx = EntIndexOf(tr.ent);
	if (idx <= 0) return 0;

	return idx;
}

enum class CiTraceOutcome { Miss, Matched, Feedback };
static CiTraceOutcome TryCiHitTrace(const CiImpact& sample, bool& headHit, bool sameBatch) {
	const float* impact = sample.point;
	// Dissolve reuses the same MASK_SHOT eye鈫抜mpact path as CI hit feedback.
	// Do not require HitModeCi 鈥� dissolve must work with hit-feedback off.
	const bool wantHit = HitModeCiAllowed();
	const bool wantDiss = DissCiWanted();
	if (!wantHit && !wantDiss && !DamageKillHudNeedsCommonImpact() && !CfXhairWanted())
		return CiTraceOutcome::Miss;

	TraceResultPod tr{};
	const int idx = TraceLocalBulletImpact(impact, tr, sameBatch);
	if (idx <= 0) return CiTraceOutcome::Miss;
	const char* cn = EntNetClassName(idx);
	const bool common = IsCommonInfectedClass(cn);
	// The same attributed impact ray can confirm an SI for the CF indicator
	// without enabling the legacy SI HP proxy or changing the CI result.
	int team = 0;
	if (!common && idx <= 64 && CfXhairWanted()
		&& EntRead(tr.ent, g_offTeam, &team) && team == 3) {
		int zombieClass = 0;
		if (EntRead(tr.ent, g_offZombieClass, &zombieClass)
			&& (zombieClass == 8 || (zombieClass >= 1 && zombieClass <= 6)))
			CfXhairNoteHit();
	}
	if (sameBatch && (!common || IsWitchClass(cn))) return CiTraceOutcome::Miss;
	if (g_optHitHead) {
		headHit = tr.hitgroup == 1;
		if (!sameBatch) {
			g_headTraceImpactAt = sample.at;
			g_headTraceEntity = headHit ? idx : 0;
		}
	}
	if (!common) {
		if (tr.hitgroup == 1 && DamageKillHudNeedsCommonImpact()
			&& EntRead(tr.ent, g_offTeam, &team) && team == 3) {
			int zombieClass = 0;
			const bool exactTank = ListenDamageSourceAvailable(ListenDamageSource::Tank);
			const bool exactSpecial = ListenDamageSourceAvailable(ListenDamageSource::Special);
			const bool tank = (exactTank || exactSpecial) && EntRead(tr.ent, g_offZombieClass, &zombieClass) && zombieClass == 8;
			if (!(tank ? exactTank : exactSpecial)) DamageKillHudOnSpecialHeadImpact(idx);
		}
		return CiTraceOutcome::Miss;
	}

	if (wantDiss)
		DissCiHurtNote(idx, tr.ent);

	// Witch hit+dmg owned by checkpoint damage when the field resolved.
	const bool isWitch = IsWitchClass(cn);
	if (ListenDamageSourceAvailable(isWitch ? ListenDamageSource::Witch : ListenDamageSource::Common))
		return CiTraceOutcome::Matched;
	if (DamageKillHudNeedsCommonImpact()) {
		if (!isWitch) DamageKillHudOnCommonImpact(idx, impact, tr.hitgroup == 1);
		else if (tr.hitgroup == 1) DamageKillHudOnSpecialHeadImpact(idx);
	}
	if (isWitch)
		g_ckptWitchCachedId = idx;
	const bool fireHit = wantHit && !(isWitch && g_offCheckpointDamageToWitch >= 0);

	if (fireHit && g_commonHitLogLeft > 0) {
		--g_commonHitLogLeft;
		Log("common-hit ent=%d hg=%d (trace)", idx, tr.hitgroup);
	}
	return fireHit ? CiTraceOutcome::Feedback : CiTraceOutcome::Matched;
}

static void RunDeferredCiTrace() {
	if (!g_pendingCiImpactScan.load(std::memory_order_acquire)) return;
	const bool remote = !ListenIsHost();
	const DWORD now = GetTickCount();
	const bool wantHit = g_hitDetectArmed.load() && HitModeCiAllowed();
	const bool wantDiss = DissCiWanted();
	const bool wantDamage = DamageKillHudNeedsCommonImpact();
	const bool suppressed = now < g_suppressCommonHitUntil;
	CiImpact batch[kCiBatchCapacity];
	unsigned n = 0;
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	const unsigned epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
		|| ((!wantHit || suppressed) && !wantDiss && !wantDamage && !CfXhairWanted())) {
		ClearCiImpactsLocked();
	} else {
		// Retain fresh remote samples across the existing 40 ms throttle. Keep
		// listen-server consumers on their original single-candidate path.
		if (!remote || now - g_lastCiTraceAt >= kCiTraceMinIntervalMs) {
			n = remote ? g_ciImpactCount : (g_ciImpactCount ? 1u : 0u);
			memcpy(batch, g_ciImpacts, n * sizeof(CiImpact));
			ClearCiImpactsLocked();
		} else if (g_ciImpactCount && now - g_ciImpacts[g_ciImpactCount - 1].at > kHeadImpactMatchMs) {
			ClearCiImpactsLocked();
		}
	}
	LeaveCriticalSection(&g_fxHpCs);

	bool tried = false;
	for (unsigned i = 0; i < n; ++i) {
		if (epoch != g_feedbackQueueEpoch.load(std::memory_order_relaxed)) break;
		if (remote && now - batch[i].at > kHeadImpactMatchMs) continue;
		bool headHit = false;
		const auto outcome = TryCiHitTrace(batch[i], headHit, tried);
		tried = true;
		if (outcome == CiTraceOutcome::Miss) continue;
		CfXhairNoteHit();
		if (outcome == CiTraceOutcome::Feedback && wantHit && !suppressed)
			QueueHitFeedback(headHit, remote ? batch[i].point : nullptr);
		break; // One plausible hit per batch: never sum estimated pellet damage.
	}
}

enum { kFxJobMax = 24 };
struct FxJob {
	uint8_t kind; // 1 = ApplyDlcFx, 2 = FireFX
	bool throttle;
	bool isKill; // FF heavy-hit style is not a kill.
	unsigned epoch;
	DWORD overlayMs;
	float x, y, z;
	DlcFx fx;
	char fireName[48];
};
// Producer fills one fixed buffer while Paint owns the other. No large stack
// array or whole-batch memcpy; the existing CS only protects publication.
static FxJob g_fxJobs[2][kFxJobMax];
static int g_fxWriteBuffer = 0;
static int g_fxJobN = 0;
static std::atomic_bool g_fxJobsPending{false};
static thread_local bool g_inFxPump = false;

static void DropQueuedFxJobsLocked() {
	for (int i = 0; i < g_fxJobN; ++i)
		g_fxJobs[g_fxWriteBuffer][i].fx.overlaySequence.reset();
	g_fxJobN = 0;
	g_fxJobsPending.store(false, std::memory_order_release);
}

void HitFeedbackClearOnMapBoundary() {
	// Jobs contain old-map entity indices/origins. Drop them atomically instead of
	// letting the first Paint of the new chapter dispatch stale FX or damage work.
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	g_feedbackQueueEpoch.fetch_add(1, std::memory_order_relaxed);
	g_lastLocalGunImpactAt = 0;
	DropQueuedFxJobsLocked();
	g_hpDropN = 0;
	g_damageEventCount = 0;
	g_hpDropsPending.store(false, std::memory_order_release);
	g_damageEventsPending.store(false, std::memory_order_release);
	ClearCiImpactsLocked();
	LeaveCriticalSection(&g_fxHpCs);
	LocalPlayResetHpLives();
	g_pendingCommonHit = false;
	g_pendingCommonHitAt = 0;
	ResetHeadHitRuntime();
	CheckpointDmgReset();
	g_ckptWitchCachedId = 0;
	g_ckptTankCachedId = 0;
	ElimCkptResetSample();
	DamageSourceHudClear();
	FriendlyFireHudClear();
	SiAggroHudClear();
	WitchRageHudClear();
	WitchHpHudClear();
	BossDmgBoardClear();
	IgniteHudClear();
	if (g_overlayClearAt)
		g_overlayBoundaryClearPending.store(true, std::memory_order_release);
}

// Pause toggle edge (Paint thread). Both directions drop queued work so stale hit/damage
// jobs never replay after the switch. The elimination checkpoint baseline is kept.
// Drops queued hit/damage feedback and any live screen overlay. Paint thread only.
static void DiscardFeedbackWork() {
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	g_feedbackQueueEpoch.fetch_add(1, std::memory_order_relaxed);
	DropQueuedFxJobsLocked();
	g_hpDropN = 0;
	g_damageEventCount = 0;
	g_hpDropsPending.store(false, std::memory_order_release);
	g_damageEventsPending.store(false, std::memory_order_release);
	ClearCiImpactsLocked();
	LeaveCriticalSection(&g_fxHpCs);
	g_pendingCommonHit = false;
	g_pendingCommonHitAt = 0;
	ResetHeadHitRuntime();
	if (g_overlayClearAt) HitFeedbackClearOverlay();
}

void HitFeedbackPauseSamplingEdgePump() {
	static bool s_applied = false;
	if (s_applied == g_optPauseSampling) return;
	s_applied = g_optPauseSampling;
	DiscardFeedbackWork();
	CheckpointDmgReset();
	DamageSourceHudClear();
	FriendlyFireHudClear();
	SiAggroHudClear();
	WitchRageHudClear();
	WitchHpHudClear();
	BossDmgBoardClear();
	IgniteHudClear();
	TeamHudResetRuntimeState();
	Log("hud pause sampling: %s", s_applied ? "paused" : "resumed");
}

static void EnqueueFxJob(const FxJob& job) {
	if (g_optPauseSampling) return;
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	if (job.epoch != g_feedbackQueueEpoch.load(std::memory_order_relaxed) || g_fxJobN >= kFxJobMax) {
		LeaveCriticalSection(&g_fxHpCs);
		return;
	}
	g_fxJobs[g_fxWriteBuffer][g_fxJobN++] = job;
	g_fxJobsPending.store(true, std::memory_order_release);
	LeaveCriticalSection(&g_fxHpCs);
}

static void DrainFxQueue() {
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	int n = g_fxJobN;
	if (n <= 0) {
		g_fxJobsPending.store(false, std::memory_order_release);
		LeaveCriticalSection(&g_fxHpCs);
		return;
	}
	if (n > kFxJobMax)
		n = kFxJobMax;
	FxJob* tmp = g_fxJobs[g_fxWriteBuffer];
	g_fxWriteBuffer ^= 1;
	g_fxJobN = 0;
	g_fxJobsPending.store(false, std::memory_order_release);
	LeaveCriticalSection(&g_fxHpCs);
	int bestKill = -1;
	for (int i = 0; i < n; ++i) {
		if (tmp[i].kind == 1 && tmp[i].isKill
			&& (bestKill < 0 || tmp[i].fx.priority >= tmp[bestKill].fx.priority))
			bestKill = i;
	}
	for (int i = 0; i < n; ++i) {
		if (tmp[i].epoch != g_feedbackQueueEpoch.load(std::memory_order_relaxed)) break;
		if (tmp[i].kind == 1)
			ApplyDlcFx(&tmp[i].fx, tmp[i].throttle, tmp[i].x, tmp[i].y, tmp[i].z,
				tmp[i].overlayMs, tmp[i].isKill, !tmp[i].isKill || i == bestKill);
		else if (tmp[i].kind == 2)
			FireFX(tmp[i].fireName, tmp[i].x, tmp[i].y, tmp[i].z);
	}
	for (int i = 0; i < n; ++i) tmp[i].fx.overlaySequence.reset();
}

// Game-thread pump: CI TraceRay + delayed hit FX + overlay clear.
// Called from EngineVGui::Paint AFTER the original engine Paint.
// Never call this from the Sleep worker.
void HitFeedbackPaintPump() {
	if (g_inFxPump) return; // Engine commands may reenter; never recycle an active batch.
	if (!g_run.load(std::memory_order_relaxed))
		return;
	const bool listenPending = ListenDamageEventsPending();
	if (g_optPauseSampling) {
		if (listenPending) DrainListenDamageEvents();
		if (g_fxJobsPending.load(std::memory_order_acquire) || g_hpDropsPending.load(std::memory_order_acquire)
			|| DamageEventQueuePending() || g_pendingCiImpactScan || g_pendingCommonHit || g_overlayClearAt)
			DiscardFeedbackWork();
		return;
	}
	const bool fxPending = g_fxJobsPending.load(std::memory_order_acquire);
	const bool hpPending = g_hpDropsPending.load(std::memory_order_acquire);
	const bool damageEventPending = DamageEventQueuePending();
	if (!fxPending && !hpPending && !damageEventPending && !listenPending && !g_pendingCiImpactScan && !g_pendingCommonHit
		&& !g_overlayClearAt)
		return;
	static bool s_pumpLogged = false;
	if (!s_pumpLogged) {
		s_pumpLogged = true;
		Log("ci-fx pump on EngineVGui::Paint (not worker/FSN)");
	}
	if (!SkeetoFeaturesOn()) {
		// Global disable must not leave queued work making this pump hot forever.
		if (listenPending) DrainListenDamageEvents();
		if (fxPending) DrainFxQueue();
		if (hpPending) DrainHpDropQueue();
		if (damageEventPending) DrainDamageEventQueue(false);
		HitFeedbackClearDeferredCiImpacts();
		g_pendingCommonHit = false;
		g_pendingCommonHitAt = 0;
		ResetHeadHitRuntime();
		if (g_overlayClearAt) HitFeedbackClearOverlay();
		return;
	}
	{
		struct PumpScope {
			PumpScope() { g_inFxPump = true; }
			~PumpScope() { g_inFxPump = false; }
		} scope;
		if (listenPending) DrainListenDamageEvents();
		if (fxPending) DrainFxQueue();
		if (hpPending) DrainHpDropQueue();
		if (damageEventPending) DrainDamageEventQueue(false);
		RunDeferredCiTrace();
		FlushPendingCommonHit();
	}
	const DWORD now = SkeetoAnimationMs();
	PumpFeedbackOverlaySequence(now);
	if (g_overlayClearAt && (LONG)(now - g_overlayClearAt) >= 0)
		HitFeedbackClearOverlay();
}
static void FireParticle(const char* effectName, float x, float y, float z, bool worldSpace) {
	if (!SkeetoFeaturesOn()) return;
	if (!effectName || !effectName[0]) return;
	// JSON permits one primary plus up to eight extra particles. At the 70 ms hit
	// cadence a pathological pack could otherwise submit 100+ systems/s and make
	// long-lived effects accumulate. Normal one/two-particle presets stay below
	// this guard; only excess combat dispatches are dropped.
	static DWORD s_budgetAt = 0;
	static int s_budgetN = 0;
	const DWORD now = GetTickCount();
	if (!s_budgetAt || now - s_budgetAt >= 1000u) {
		s_budgetAt = now;
		s_budgetN = 0;
	}
	if (s_budgetN >= 32) return;
	++s_budgetN;
	if (!g_dispatch || !IsExec((void*)g_dispatch)) {
		if (g_feedbackLogLeft > 0) {
			--g_feedbackLogLeft;
			Log("particle SKIP dispatch=null name=%s", effectName);
		}
		return;
	}
	// Combat Dispatch: do not PrecacheParticleSystem here (MDL/datacache). Names were
	// precached at connect/loading.
	if (worldSpace) {
		g_fxOrigin[0] = x; g_fxOrigin[1] = y; g_fxOrigin[2] = z;
		g_fxAngles[0] = 0.f; g_fxAngles[1] = 270.f; g_fxAngles[2] = 0.f;
	} else {
		g_fxOrigin[0] = 0.f; g_fxOrigin[1] = 0.f; g_fxOrigin[2] = 0.f;
		g_fxAngles[0] = 0.f; g_fxAngles[1] = 0.f; g_fxAngles[2] = 0.f;
	}
	g_dispatch(effectName, g_fxOrigin, g_fxAngles, 2, 0, 0);
	if (g_feedbackLogLeft > 0) {
		--g_feedbackLogLeft;
		Log("particle '%s' world=%d at %.0f %.0f %.0f", effectName, worldSpace ? 1 : 0, x, y, z);
	}
}

static bool StartFeedbackOverlay(const DlcFx* fx, DWORD defaultOverlayMs, DWORD now) {
	if (!g_optIcon || !fx) return false;
	if (!fx->overlay[0] && !fx->overlaySequence) return false;

	g_overlaySequence.reset();
	g_overlaySequenceCount = 0;
	g_overlaySequenceIndex = 0;
	g_overlaySequenceStartAt = 0;
	g_overlaySequenceStepMs = 0;

	const char* first = fx->overlay;
	DWORD stepMs = 0;
	if (fx->overlaySequence) {
		g_overlaySequence = fx->overlaySequence;
		g_overlaySequenceCount = fx->OverlayFrameCount();
		first = g_overlaySequence->front().data();
		stepMs = fx->overlayStepMs > 0 ? (DWORD)fx->overlayStepMs : 40u;
		if (stepMs < 16u) stepMs = 16u;
		if (stepMs > 1000u) stepMs = 1000u;
		// The overlay owner has a hard five-second lifetime. Keep every accepted
		// sequence playable within that same bound instead of silently clearing
		// a long-step sequence before it reaches its final entry.
		const DWORD maxStepMs = 5000u / (DWORD)g_overlaySequenceCount;
		if (stepMs > maxStepMs) stepMs = maxStepMs;
		g_overlaySequenceStartAt = now;
		g_overlaySequenceStepMs = stepMs;
	}
	if (!first[0]) {
		g_overlaySequence.reset();
		g_overlaySequenceCount = 0;
		return false;
	}

	UnlockOverlayCommand();
	char cmd[160]{};
	snprintf(cmd, sizeof(cmd), "r_screenoverlay %s", first);
	EngClientCmd(cmd);

	DWORD clearMs = (fx->overlayMs > 0) ? (DWORD)fx->overlayMs : defaultOverlayMs;
	if (g_overlaySequenceCount > 0) {
		const DWORD sequenceMs = stepMs * (DWORD)g_overlaySequenceCount;
		if (clearMs < sequenceMs) clearMs = sequenceMs;
	}
	if (clearMs < 40u) clearMs = 40u;
	if (clearMs > 5000u) clearMs = 5000u;
	g_overlayClearAt = now + clearMs;
	return true;
}

static void PumpFeedbackOverlaySequence(DWORD now) {
	if (g_overlaySequenceCount <= 1 || !g_overlaySequenceStartAt || !g_overlaySequenceStepMs)
		return;
	DWORD elapsed = now - g_overlaySequenceStartAt;
	int target = (int)(elapsed / g_overlaySequenceStepMs);
	if (target >= g_overlaySequenceCount) target = g_overlaySequenceCount - 1;
	if (target <= g_overlaySequenceIndex) return;
	// Low FPS skips directly to the correct frame instead of issuing a burst of
	// stale commands. At most one engine command is sent per Paint.
	g_overlaySequenceIndex = target;
	UnlockOverlayCommand();
	char cmd[160]{};
	snprintf(cmd, sizeof(cmd), "r_screenoverlay %s", (*g_overlaySequence)[target].data());
	EngClientCmd(cmd);
}

static void ApplyDlcFx(const DlcFx* fx, bool throttle, float wx, float wy, float wz,
	DWORD defaultOverlayMs, bool isKill, bool overlayAndSound) {
	if (!SkeetoFeaturesOn()) return;
	if (!fx || !fx->used) return;
	if (!g_optSound && !g_optIcon) return;
	if (!g_inFxPump) {
		FxJob job{};
		job.kind = 1;
		job.throttle = throttle;
		job.isKill = isKill;
		job.epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
		job.overlayMs = defaultOverlayMs;
		job.x = wx; job.y = wy; job.z = wz;
		job.fx = *fx;
		EnqueueFxJob(job);
		return;
	}
	DWORD now = GetTickCount();
	if (throttle && now - g_lastHitFeedbackAt < 70)
		return;
	g_lastHitFeedbackAt = now;

	// overlay is always fullscreen (r_screenoverlay). world:true only affects particle
	// spawn coords 鈥� do NOT gate overlay on worldSpace (SI hit can have both).
	if (overlayAndSound) StartFeedbackOverlay(fx, defaultOverlayMs, SkeetoAnimationMs());
	if (g_optIcon && fx->particle[0])
		FireParticle(fx->particle, wx, wy, wz, fx->worldSpace);
	if (g_optIcon) {
		for (int i = 0; i < fx->particleExtraCount; ++i) {
			if (fx->particleExtra[i][0])
				FireParticle(fx->particleExtra[i], wx, wy, wz, fx->worldSpace);
		}
	}
	char snd[96]{};
	const bool haveSnd = overlayAndSound && g_optSound && DlcPickSound(fx, snd, sizeof(snd));
	if (haveSnd)
		PlayHitSound(snd);

	if (g_feedbackLogLeft > 0) {
		--g_feedbackLogLeft;
		Log("dlc-fx ov=%s ovSeq=%d pt=%s extras=%d snd=%s sndPool=%d pri=%d world=%d ovMs=%d",
			fx->overlay, fx->OverlayFrameCount(), fx->particle, fx->particleExtraCount,
			haveSnd ? snd : "-", fx->soundExtraCount, fx->priority,
			fx->worldSpace ? 1 : 0,
			fx->overlayMs > 0 ? fx->overlayMs : (int)defaultOverlayMs);
	}
}

void HitFeedbackClearOverlay() {
	UnlockOverlayCommand();
	EngClientCmd("r_screenoverlay \"\"");
	g_overlayClearAt = 0;
	g_overlaySequence.reset();
	g_overlaySequenceCount = 0;
	g_overlaySequenceIndex = 0;
	g_overlaySequenceStartAt = 0;
	g_overlaySequenceStepMs = 0;
}

static bool IsMeleeWeaponName(const char* w) {
	if (!w || !w[0]) return false;
	if (!_stricmp(w, "melee") || !_stricmp(w, "weapon_melee") || !_stricmp(w, "chainsaw")
		|| !_stricmp(w, "weapon_chainsaw"))
		return true;
	if (strstr(w, "melee") || strstr(w, "Melee")) return true;
	static const char* kMelee[] = {
		"katana", "fireaxe", "machete", "crowbar", "cricket_bat", "baseball_bat",
		"electric_guitar", "frying_pan", "golfclub", "pitchfork", "shovel",
		"tonfa", "knife", "riotshield", "guitar", "pan", "bat",
		nullptr
	};
	for (int i = 0; kMelee[i]; ++i) {
		if (!_stricmp(w, kMelee[i]))
			return true;
	}
	return false;
}

static bool WeaponIsMelee(const char* wpn) {
	return wpn && wpn[0] && IsMeleeWeaponName(wpn);
}

// Prefer networked melee_kill stamp; infected_death often lacks a usable weapon string.
bool EventWeaponIsMelee(void* ev) {
	const DWORD nowMk = GetTickCount();
	if (g_meleeKillAt && (nowMk - g_meleeKillAt) < 250u && g_meleeKillUid > 0) {
		int atk = EvInt(ev, "attacker", 0);
		if (atk <= 0) atk = EvInt(ev, "userid", 0);
		if (atk > 0 && atk == g_meleeKillUid)
			return true;
	}
	const char* wpn = EvStr(ev, "weapon");
	if (WeaponIsMelee(wpn))
		return true;
	if (wpn && wpn[0]) {
		// Named firearm / explosive 鈥� trust the event.
		if (!_stricmp(wpn, "world") || !_stricmp(wpn, "player") || !_stricmp(wpn, "entityflame")
			|| !_stricmp(wpn, "inferno") || !_stricmp(wpn, "prop_minigun") || !_stricmp(wpn, "prop_mounted_machine_gun"))
			return false;
		// Non-empty non-melee string (smg, rifle, ...) > not melee.
		if (!IsMeleeWeaponName(wpn))
			return false;
	}
	if (g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000)
		return false;
	const int local = EngLocal();
	if (local <= 0) return false;
	void* me = EntGet(local);
	if (!EntReadable(me)) return false;
	int* ph = (int*)((uint8_t*)me + g_offActiveWeapon);
	if (!PtrCommitted(ph)) return false;
	const int idx = EntIndexFromHandle(*ph);
	if (idx <= 0) return false;
	const int k = TeamHudWepKind(EntNetClassName(idx));
	return k == TW_Melee || k == TW_Saw;
}

bool VictimWasAirborne(int ve, bool jockey, bool useLocalHit) {
	if (jockey) return WorldNoticeJockeyHighEnough(ve);
	if (ve <= 0 || ve >= 65) return false;
	const DWORD now = GetTickCount();
	const bool recentAttackAirHit = useLocalHit && g_localAirHitAt[ve] != 0
		&& (now - g_localAirHitAt[ve] <= 250u);
	void* victim = EntGet(ve);
	if (!EntReadable(victim) || g_offLifeState < 0 || g_offLifeState > 0x4000)
		return recentAttackAirHit;
	const unsigned char* lifeState = (const unsigned char*)victim + g_offLifeState;
	if (!PtrCommitted(lifeState) || *lifeState != 0)
		// Hunter death can clear live flags before player_death reaches us; prefer
		// its ability state or the preceding qualified hurt snapshot.
		return WorldNoticeReadAttackLeap(victim, 3) || recentAttackAirHit;
	if (g_offFlags < 0 || g_offFlags > 0x4000)
		return recentAttackAirHit;
	const int* flags = (const int*)((const uint8_t*)victim + g_offFlags);
	if (!PtrCommitted(flags)) return recentAttackAirHit;
	// A confirmed live ground contact cancels a preceding sample.  While still
	// airborne, accept the live attack state or the very recent hurt snapshot in
	// case the death transition already cleared that state before player_death.
	if ((*flags & 1) != 0) return false;
	return WorldNoticeReadAttackLeap(victim, 3) || recentAttackAirHit;
}

bool VictimWasAirborne(int ve, bool jockey) {
	return VictimWasAirborne(ve, jockey, true);
}

void FireFX(const char* name, float x, float y, float z) {
	if (!SkeetoFeaturesOn()) return;
	// Special SI kill FX: DIY dual channel.
	// - particle > always world-space (victim origin)
	// - overlay > screen overlay only if JSON sets a real overlay path
	//   (leave empty when material is SpriteCard particle sheet)
	if (!g_optKillFx) return;
	if (!name || !name[0]) return;
	if (!g_inFxPump) {
		FxJob job{};
		job.kind = 2;
		job.epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
		job.x = x; job.y = y; job.z = z;
		strncpy(job.fireName, name, sizeof(job.fireName) - 1);
		EnqueueFxJob(job);
		return;
	}

	DlcFx fx{};
	const char* effect = name;
	char snd[96]{};
	bool haveSnd = false;
	if (DlcResolveNamed("fx", name, &fx)) {
		if (fx.particle[0])
			effect = fx.particle;
		else
			effect = nullptr; // JSON explicitly disabled particle
		haveSnd = g_optSound && DlcPickSound(&fx, snd, sizeof(snd));
	}

	if (effect && effect[0])
		FireParticle(effect, x, y, z, true);
	// Optional extras from JSON "particles" (same world origin as primary).
	for (int i = 0; i < fx.particleExtraCount; ++i) {
		if (fx.particleExtra[i][0])
			FireParticle(fx.particleExtra[i], x, y, z, true);
	}

	StartFeedbackOverlay(&fx, kOverlayClearMsFx, SkeetoAnimationMs());

	if (haveSnd)
		PlayHitSound(snd);

	if (g_feedbackLogLeft > 0) {
		--g_feedbackLogLeft;
		Log("FireFX name=%s pt=%s ov=%s ovSeq=%d", name, effect ? effect : "",
			fx.overlay, fx.OverlayFrameCount());
	}
}

bool IsLocalAttacker(void* ev) {
	if (!ev) return false;
	if (g_localUserId <= 0)
		RefreshLocalUserId();
	int local = EngLocal();
	int atkUid = EvInt(ev, "attacker");
	int atkEntId = EvInt(ev, "attackerentid");

	if (atkUid > 0 && g_localUserId > 0 && atkUid == g_localUserId)
		return true;
	if (local > 0 && atkUid > 0 && EngPlayerForUserID(atkUid) == local)
		return true;
	if (local > 0 && atkEntId > 0 && atkEntId == local)
		return true;
	return false;
}

static bool CiChannelOn() {
	const char* id = DlcGetSelected("ci");
	return id && id[0] && _stricmp(id, "off") != 0;
}

static bool SiChannelOn() {
	const char* id = DlcGetSelected("si");
	return id && id[0] && _stricmp(id, "off") != 0;
}

// SI entry points require an enabled SI channel. Sources are explicit, never
// substituted merely because the chosen event/pack has no corresponding media.
static void AssembleSiFx(const DlcFx* si, bool haveSi, const DlcFx* ci, bool haveCi, DlcFx* out) {
	*out = {};
	const DlcFx* visual = g_optSiVisual ? (haveSi ? si : nullptr) : (haveCi ? ci : nullptr);
	const DlcFx* sound = g_optSiSound ? (haveSi ? si : nullptr) : (haveCi ? ci : nullptr);
	if (visual) *out = *visual;
	else if (!sound) return;
	const bool hasVisual = out->overlay[0] || out->overlaySequence
		|| out->particle[0] || out->particleExtraCount > 0;
	if (!hasVisual && sound) out->priority = sound->priority;

	out->sound[0] = 0;
	out->soundExtraCount = 0;
	if (sound) {
		memcpy(out->sound, sound->sound, sizeof(out->sound));
		memcpy(out->soundExtra, sound->soundExtra, sizeof(out->soundExtra));
		out->soundExtraCount = sound->soundExtraCount;
	}
	out->sound[sizeof(out->sound) - 1] = 0;
	out->used = hasVisual || out->sound[0] || out->soundExtraCount > 0;
}

static std::atomic<unsigned> g_bloodSplatDue{0};
static std::atomic<unsigned> g_bloodSplatCooldown{0};

void HitFeedbackMenuOnBloodSplatDisabled() {
	g_bloodSplatDue.store(0, std::memory_order_release);
}

void HitFeedbackBloodSplatReset() {
	g_bloodSplatDue.store(0, std::memory_order_relaxed);
	g_bloodSplatCooldown.store(0, std::memory_order_relaxed);
}

static void BloodSplatNoteHit() {
	if (!g_optBloodSplat || !g_optSound || !SkeetoFeaturesOn()) return;
	const DWORD now = GetTickCount();
	const unsigned due = g_bloodSplatDue.load(std::memory_order_acquire);
	if (due && (LONG)(due - now) > 0) return;
	const unsigned cooldown = g_bloodSplatCooldown.load(std::memory_order_acquire);
	if (cooldown && (LONG)(cooldown - now) > 0) return;
	g_bloodSplatDue.store(now + 200u + (now & 127u), std::memory_order_release);
	g_bloodSplatCooldown.store(now + 250u, std::memory_order_release);
}

void HitFeedbackBloodSplatPaint() {
	if (!g_optBloodSplat && !g_bloodSplatDue.load(std::memory_order_relaxed)) return;
	const unsigned due = g_bloodSplatDue.load(std::memory_order_acquire);
	if (!due) return;
	const DWORD now = GetTickCount();
	if ((LONG)(now - due) < 0) return;
	g_bloodSplatDue.store(0, std::memory_order_release);
	if (!g_optBloodSplat || !g_optSound || !SkeetoFeaturesOn() || !EngInGame() || EngDrawingLoading())
		return;
	static const char* kSplat[] = {
		"player/survivor/splat/zombie_blood_spray_01.wav",
		"player/survivor/splat/zombie_blood_spray_02.wav",
		"player/survivor/splat/zombie_blood_spray_03.wav",
		"player/survivor/splat/zombie_blood_spray_04.wav",
		"player/survivor/splat/zombie_blood_spray_05.wav",
		"player/survivor/splat/zombie_blood_spray_06.wav",
	};
	static unsigned s_rng = 0x6C078965u;
	static int s_last = -1;
	s_rng = s_rng * 1664525u + 1013904223u;
	int pick = (int)((s_rng >> 16) % 6);
	if (pick == s_last) pick = (pick + 1) % 6;
	s_last = pick;
	EngEmitLocalSfxBus(kSplat[pick], 0.5f,
		g_optFeedbackInterruptSound ? SfxEmitBus::InterruptFeedback : SfxEmitBus::ClientUx);
}

void HitFeedbackCi(const char* kind, bool throttle, bool meleeKill, bool ignoreHitModeGate,
	float wx, float wy, float wz) {
	if (!kind || !kind[0] || !g_engine || !EngInGame()) return;
	if (!CiChannelOn()) return;
	if (!g_optSound && !g_optIcon) return;

	const bool isHit = !_stricmp(kind, "hit") || !_stricmp(kind, "hit_head");
	if (isHit && !ignoreHitModeGate && !HitModeCiAllowed()) return;
	// Shotgun pellet storms: skip resolve work when hit FX already played.
	if (throttle && isHit) {
		DWORD now = GetTickCount();
		if (now - g_lastHitFeedbackAt < 70)
			return;
	}
	const bool isHs = !_stricmp(kind, "headshot");
	const DlcStyle* ciStyle = DlcFindStyle(DlcGetSelected("ci"));
	if (!isHit)
		FeedbackAdvanceStreak(ciStyle, &g_ciStreak, &g_ciStreakLastKillAt);
	const bool ciMelee = !isHit && meleeKill;
	if (ciMelee)
		FeedbackAdvanceMeleeStreak(ciStyle, &g_ciMeleeStreak, &g_ciMeleeLastKillAt);
	else if (!isHit) {
		// Only a non-melee kill breaks the knife streak; a non-killing hit keeps it.
		g_ciMeleeStreak = 0;
		g_ciMeleeLastKillAt = 0;
	}
	DlcFx fx{};
	BloodSplatNoteHit();
	const bool resolved = isHit ? DlcResolve("ci", kind, isHs, false, 0, 0, &fx)
		: FeedbackResolveKill("ci", kind, isHs, ciMelee, g_ciStreak, g_ciMeleeStreak,
			&g_ciVoiceStreak, g_optSound, &fx);
	if (!resolved) return;
	ApplyDlcFx(&fx, throttle, wx, wy, wz, isHit ? kOverlayClearMsHit : kOverlayClearMs, !isHit);
}

bool HitFeedbackBossActiveAttack(DWORD now) {
	if (!g_optBossHitActiveOnly) return true;
	const DWORD impact = g_lastLocalGunImpactAt.load(std::memory_order_relaxed);
	const DWORD melee = g_meleeAttackUntil.load(std::memory_order_relaxed);
	return (impact && now - impact < 180u) || (melee && static_cast<LONG>(melee - now) >= 0);
}

void HitFeedbackListenHit(bool witch, int hitgroup, const float* point) {
	if (!witch) g_pendingCommonHit = false;
	const DWORD now = GetTickCount();
	if (now < g_suppressCommonHitUntil || (witch && !HitFeedbackBossActiveAttack(now))) return;
	HitFeedbackCi(g_optHitHead && hitgroup == 1 ? "hit_head" : "hit", true, false,
		witch && HitModeSiAllowed(), point[0], point[1], point[2]);
}

void HitFeedbackFf(int dmg, float wx, float wy, float wz) {
	if (!g_optFf || !g_engine || !EngInGame()) return;
	if (!g_optSound && !g_optIcon) return;
	DlcFx fx{};
	if (!DlcResolve("ff", dmg >= 15 ? "kill" : "hit", false, false, 0, 0, &fx))
		return;
	const bool isHit = (dmg < 15);
	ApplyDlcFx(&fx, true, wx, wy, wz, isHit ? kOverlayClearMsHit : kOverlayClearMs);
}

static bool HeadHitMediaEnabled(const char* channel, bool visual, bool sound) {
	if (!visual && !sound) return false;
	const DlcStyle* style = DlcFindStyle(DlcGetSelected(channel));
	if (!style || !style->hitHead.used) return false;
	const DlcFx& fx = style->hitHead;
	return (visual && (fx.overlay[0] || fx.overlaySequence || fx.particle[0] || fx.particleExtraCount))
		|| (sound && (fx.sound[0] || fx.soundExtraCount));
}

static bool MatchSiHeadImpact(int victim, DWORD now) {
	if (!g_optHitHead || victim <= 0 || now < g_suppressCommonHitUntil) return false;
	const DWORD recent = g_lastLocalGunImpactAt.load(std::memory_order_relaxed);
	if (!recent || now - recent > kHeadImpactMatchMs) return false;
	if (!HeadHitMediaEnabled("si", g_optIcon && g_optSiVisual, g_optSound && g_optSiSound)
		&& !HeadHitMediaEnabled("ci", g_optIcon && !g_optSiVisual, g_optSound && !g_optSiSound))
		return false;

	// Give the ordinary CI ray first use of the shared trace budget.
	if (g_pendingCiImpactScan) RunDeferredCiTrace();
	if (g_headTraceImpactAt != recent) {
		if (now - g_lastCiTraceAt < kCiTraceMinIntervalMs) return false;
		float impact[3]{};
		EnterCriticalSection(&g_fxHpCs);
		const bool current = g_lastLocalGunImpactAt.load(std::memory_order_relaxed) == recent;
		if (current) memcpy(impact, g_lastImpactPos, sizeof(impact));
		LeaveCriticalSection(&g_fxHpCs);
		if (!current) return false;
		TraceResultPod tr{};
		const int hit = TraceLocalBulletImpact(impact, tr);
		g_headTraceImpactAt = recent;
		g_headTraceEntity = tr.hitgroup == 1 ? hit : 0;
	}
	if (g_headTraceEntity != victim) return false;
	g_headTraceEntity = 0;
	return true;
}

void HitFeedbackSiHit(float wx, float wy, float wz, int gunVictim, int serverHitgroup) {
	if (!HitModeSiAllowed() || !SiChannelOn()) return;
	// Coalesce hit feedback before resolving its style.
	DWORD now = GetTickCount();
	if (now - g_lastHitFeedbackAt < 70)
		return;
	BloodSplatNoteHit();

	DlcFx si{}, ci{};
	const bool head = serverHitgroup >= 0 ? g_optHitHead && serverHitgroup == 1 : MatchSiHeadImpact(gunVictim, now);
	const char* kind = head ? "hit_head" : "hit";
	const bool haveSi = (g_optSiVisual || g_optSiSound) && DlcResolve("si", kind, false, false, 0, 0, &si);
	const bool needCi = !g_optSiVisual || !g_optSiSound;
	const bool haveCi = needCi && CiChannelOn() && DlcResolve("ci", kind, false, false, 0, 0, &ci);
	if (!haveSi && !haveCi) return;

	DlcFx out{};
	AssembleSiFx(&si, haveSi, &ci, haveCi, &out);
	if (!out.used) return;
	ApplyDlcFx(&out, true, wx, wy, wz, kOverlayClearMsHit);
	if (g_feedbackLogLeft > 0) {
		--g_feedbackLogLeft;
		Log("si-hit siVis=%d siSnd=%d ov=%s pt=%s snd=%s",
			g_optSiVisual ? 1 : 0, g_optSiSound ? 1 : 0,
			out.overlay[0] ? out.overlay : "-",
			out.particle[0] ? out.particle : "-",
			out.sound[0] ? out.sound : "-");
	}
}

static int FeedbackStreakMax(const DlcStyle* st) {
	if (!st || !st->streakEnabled) return 0;
	int limit = 10;
	if (st->streakWrap > 0 && st->streakWrap < limit)
		limit = st->streakWrap;
	for (int i = limit; i >= 1; --i)
		if (st->streakSlot[i]) return i;
	return 0;
}

static void FeedbackAdvanceStreak(const DlcStyle* style, int* streak, DWORD* lastKillAt) {
	if (!streak || !lastKillAt) return;
	if (g_feedbackStreakWindowSec <= 0) {
		++*streak;
		*lastKillAt = 0;
		return;
	}
	const int maxStreak = FeedbackStreakMax(style);
	if (maxStreak <= 0) {
		*streak = 0;
		*lastKillAt = 0;
		return;
	}
	const DWORD now = GetTickCount();
	const DWORD windowMs = (DWORD)g_feedbackStreakWindowSec * 1000u;
	const bool inWindow = *lastKillAt && (DWORD)(now - *lastKillAt) < windowMs;
	if (!inWindow)
		*streak = 1;
	else if (*streak < maxStreak)
		++*streak;
	else
		*streak = maxStreak;
	*lastKillAt = now;
}

static int FeedbackMeleeStreakMax(const DlcStyle* st) {
	if (!st) return 0;
	const int limit = st->streakWrap > 0 && st->streakWrap < 11 ? st->streakWrap : 11;
	if (st->meleeStreakSlot[11]) return limit; // Allow the default beyond the last exact slot.
	for (int i = limit < 10 ? limit : 10; i >= 2; --i)
		if (st->meleeStreakSlot[i]) return i;
	return 0;
}

static void FeedbackAdvanceMeleeStreak(const DlcStyle* style, int* streak, DWORD* lastKillAt) {
	if (!streak || !lastKillAt) return;
	if (g_feedbackStreakWindowSec <= 0) {
		++*streak;
		*lastKillAt = 0;
		return;
	}
	const int maxStreak = FeedbackMeleeStreakMax(style);
	const DWORD now = GetTickCount();
	if (maxStreak <= 0) {
		// No melee-streak badges: every knife kill is the first (knife badge).
		*streak = 1;
		*lastKillAt = now;
		return;
	}
	const DWORD windowMs = (DWORD)g_feedbackStreakWindowSec * 1000u;
	const bool inWindow = *lastKillAt && (DWORD)(now - *lastKillAt) < windowMs;
	if (!inWindow)
		*streak = 1;
	else if (*streak < maxStreak)
		++*streak;
	else
		*streak = maxStreak;
	*lastKillAt = now;
}

static bool FeedbackResolveKill(const char* channel, const char* kind, bool headshot, bool melee,
	int streak, int meleeStreak, FeedbackVoiceStreak* voiceStreak, bool useVoice, DlcFx* out) {
	const bool haveBase = DlcResolve(channel, kind, headshot, melee, streak, meleeStreak, out);
	if (!useVoice) return haveBase;
	const char* id = DlcGetSoundSelected(channel);
	if (!_stricmp(id, "off")) {
		if (voiceStreak) *voiceStreak = {};
		out->sound[0] = 0;
		out->soundExtraCount = 0;
		out->used = out->overlay[0] || out->overlaySequence || out->particle[0] || out->particleExtraCount;
		return out->used; // Explicit mute, not a missing pack.
	}
	const DlcStyle* voice = _stricmp(id, "follow") ? DlcFindStyle(id) : nullptr;
	if (!voice || _stricmp(voice->channel, channel)) {
		if (voiceStreak) *voiceStreak = {};
		return haveBase;
	}

	int voiceCount = streak;
	int voiceMeleeCount = 0;
	if (voiceStreak) {
		if (_stricmp(voiceStreak->source, id))
			*voiceStreak = {};
		memcpy(voiceStreak->source, voice->id, sizeof(voiceStreak->source));
		FeedbackAdvanceStreak(voice, &voiceStreak->count, &voiceStreak->lastKillAt);
		voiceCount = voiceStreak->count;
		if (melee)
			FeedbackAdvanceMeleeStreak(voice, &voiceStreak->meleeCount, &voiceStreak->meleeLastKillAt);
		else {
			voiceStreak->meleeCount = 0;
			voiceStreak->meleeLastKillAt = 0;
		}
		voiceMeleeCount = voiceStreak->meleeCount;
	}

	DlcFx audio{};
	if (!DlcResolveForStyle(voice, kind, headshot, melee, voiceCount, voiceMeleeCount, &audio, true))
		return haveBase; // Missing media retains the ordinary sound in this channel.
	if (!out->overlay[0] && !out->overlaySequence && !out->particle[0] && !out->particleExtraCount)
		out->priority = audio.priority;
	memcpy(out->sound, audio.sound, sizeof(out->sound));
	memcpy(out->soundExtra, audio.soundExtra, sizeof(out->soundExtra));
	out->soundExtraCount = audio.soundExtraCount;
	out->used = true;
	return true;
}

static void FeedbackSiKill(void* ev) {
	if (!g_engine || !EngInGame() || !ev || !SiChannelOn()) return;
	if (!g_optSound && !g_optIcon) return;
	BloodSplatNoteHit();
	g_suppressCommonHitUntil = GetTickCount() + 400;

	bool hs = EvBool(ev, "headshot") || EvInt(ev, "hitgroup", 0) == 1;
	bool melee = EventWeaponIsMelee(ev);
	constexpr int kDmgBlast = 1 << 6; // Source DMG_BLAST in player_death.type.
	const char* kind = (EvInt(ev, "type", 0) & kDmgBlast) ? "grenade" : "kill";
	const DlcStyle* siStyle = DlcFindStyle(DlcGetSelected("si"));
	FeedbackAdvanceStreak(siStyle, &g_siStreak, &g_siStreakLastKillAt);
	if (melee)
		FeedbackAdvanceMeleeStreak(siStyle, &g_siMeleeStreak, &g_siMeleeLastKillAt);
	else {
		g_siMeleeStreak = 0;
		g_siMeleeLastKillAt = 0;
	}

	DlcFx si{}, ci{};
	const bool haveSi = (g_optSiVisual || g_optSiSound)
		&& FeedbackResolveKill("si", kind, hs, melee, g_siStreak, g_siMeleeStreak, &g_siVoiceStreak,
			g_optSound && g_optSiSound, &si);
	const bool needCi = !g_optSiVisual || !g_optSiSound;
	const bool haveCi = needCi && CiChannelOn()
		&& FeedbackResolveKill("ci", kind, hs, melee && !hs, 0, 0, nullptr,
			g_optSound && !g_optSiSound, &ci);
	if (!haveSi && !haveCi) {
		Log("si-kill: no si/ci resolve (si=%s ci=%s)",
			DlcGetSelected("si")[0] ? DlcGetSelected("si") : "off",
			DlcGetSelected("ci")[0] ? DlcGetSelected("ci") : "off");
		return;
	}

	float wx = EvFloat(ev, "victim_x"), wy = EvFloat(ev, "victim_y"), wz = EvFloat(ev, "victim_z");
	if (wx == 0.f && wy == 0.f && wz == 0.f && g_haveImpactPos) {
		wx = g_lastImpactPos[0]; wy = g_lastImpactPos[1]; wz = g_lastImpactPos[2];
	}

	DlcFx out{};
	AssembleSiFx(&si, haveSi, &ci, haveCi, &out);
	if (!out.used) return;
	ApplyDlcFx(&out, false, wx, wy, wz, kOverlayClearMs, true);
	Log("feedback si kill streak=%d window=%d hs=%d melee=%d siVis=%d siSnd=%d ov=%s pt=%s snd=%s",
		g_siStreak, g_feedbackStreakWindowSec, hs ? 1 : 0, melee ? 1 : 0,
		g_optSiVisual ? 1 : 0, g_optSiSound ? 1 : 0,
		out.overlay[0] ? out.overlay : "-",
		out.particle[0] ? out.particle : "-",
		out.sound[0] ? out.sound : "-");
}

void HitFeedbackOnBulletImpact(void* ev) {
	const unsigned epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
	// Local gun impacts: stamp coords. CI TraceRay is deferred to EngineVGui::Paint
	// (same MASK_SHOT eye鈫抜mpact as before 鈥� not run inside FireGameEvent / FSN).
	if (g_localUserId <= 0)
		RefreshLocalUserId();
	int uid = EvInt(ev, "userid");
	if (uid <= 0 || g_localUserId <= 0 || uid != g_localUserId)
		return;
	if (!NeedGunHitAttribution() && !g_optClientInfectedHp && !g_optClientDmgNum
		&& !DissCiWanted() && !DamageKillHudNeedsCommonImpact())
		return;

	DWORD now = GetTickCount();
	const float point[3] = { EvFloat(ev, "x"), EvFloat(ev, "y"), EvFloat(ev, "z") };
	FxHpCsEnsure();
	EnterCriticalSection(&g_fxHpCs);
	if (epoch != g_feedbackQueueEpoch.load(std::memory_order_relaxed)) {
		LeaveCriticalSection(&g_fxHpCs);
		return;
	}
	memcpy(g_lastImpactPos, point, sizeof(point));
	g_haveImpactPos = true;
	g_lastLocalGunImpactAt.store(now, std::memory_order_relaxed);
	// Keep the dissolve/3D path even when hit feedback is off or suppressed.
	if (!g_optPauseSampling && (DissCiWanted() || DamageKillHudNeedsCommonImpact() || CfXhairWanted()
		|| (HitModeCiAllowed() && g_hitDetectArmed.load() && now >= g_suppressCommonHitUntil
			&& !g_pendingCommonHit)))
		QueueCiImpactLocked(point, now, !ListenIsHost());
	LeaveCriticalSection(&g_fxHpCs);
}


void HitFeedbackOnKill(void* ev, bool specialInfected) {
	if (!IsLocalAttacker(ev)) return;
	if (CfFeedbackWanted()) {
		if (!specialInfected) {
			if (!CkptZombieKillsReady()) CfFeedbackEnqueue(2, 0, 100, 0, 0, 0);
		} else {
			static const char* const names[] = {"Tank", "Witch", "Smoker", "Boomer", "Hunter", "Spitter", "Jockey", "Charger"};
			const char* name = EvStr(ev, "victimname");
			if (name) {
				for (int i = 0; i < 8; ++i) {
					if (_stricmp(name, names[i])) continue;
					const int uid = EvInt(ev, "userid", 0);
					const int ent = uid > 0 ? EngPlayerForUserID(uid) : 0;
					CfFeedbackEnqueue(2, CfFeedbackSiTarget(ent), 100, 1, 0, i + 1);
					break;
				}
			}
		}
	}
	const bool blast = specialInfected ? (EvInt(ev, "type", 0) & (1 << 6)) != 0 : EvBool(ev, "blast");
	if (!blast) CfXhairNoteHit();
	g_pendingCommonHit = false;
	g_pendingCommonHitAt = 0;
	// Keep the last bullet Trace armed for dissolve. One-shot CI kills otherwise lose
	// the only DissCiHurtNote chance when this clears before Paint runs the Trace.
	if (!DissCiWanted() && !DamageKillHudNeedsCommonImpact())
		HitFeedbackClearDeferredCiImpacts();
	g_suppressCommonHitUntil = GetTickCount() + 400;
	if (specialInfected)
		FeedbackSiKill(ev);
	else {
		if (!CiChannelOn())
			return;
		bool hs = EvBool(ev, "headshot");
		bool melee = EventWeaponIsMelee(ev);
		float wx = 0.f, wy = 0.f, wz = 0.f;
		if (g_haveImpactPos) {
			wx = g_lastImpactPos[0]; wy = g_lastImpactPos[1]; wz = g_lastImpactPos[2];
		}
		if (hs)
			HitFeedbackCi("headshot", false, melee, false, wx, wy, wz);
		else
			HitFeedbackCi(EvBool(ev, "blast") ? "grenade" : "kill", false, melee, false, wx, wy, wz);
	}
}


static const int kKillStreakWindows[] = { 3, 5, 8, 10, 20, 30, 60, 0 };
static constexpr int kKillStreakWindowCount = sizeof(kKillStreakWindows) / sizeof(kKillStreakWindows[0]);

void HitFeedbackCycleStreakWindow(int dir) {
	HitFeedbackClampStreakWindow();
	for (int i = 0; i < kKillStreakWindowCount; ++i) {
		if (g_feedbackStreakWindowSec != kKillStreakWindows[i]) continue;
		g_feedbackStreakWindowSec = kKillStreakWindows[(i + dir + kKillStreakWindowCount) % kKillStreakWindowCount];
		HitFeedbackResetStyleStreaks();
		return;
	}
}

void HitFeedbackResetStyleStreaks() {
	g_ciStreak = 0;
	g_siStreak = 0;
	g_ciStreakLastKillAt = 0;
	g_siStreakLastKillAt = 0;
	g_ciMeleeStreak = 0;
	g_siMeleeStreak = 0;
	g_ciMeleeLastKillAt = 0;
	g_siMeleeLastKillAt = 0;
	g_ciVoiceStreak = {};
	g_siVoiceStreak = {};
}

void HitFeedbackResetChannelStreak(const char* channel, bool voiceOnly) {
	const bool common = !_stricmp(channel, "ci");
	if (voiceOnly) {
		(common ? g_ciVoiceStreak : g_siVoiceStreak) = {};
	} else {
		(common ? g_ciStreak : g_siStreak) = 0;
		(common ? g_ciStreakLastKillAt : g_siStreakLastKillAt) = 0;
		(common ? g_ciMeleeStreak : g_siMeleeStreak) = 0;
		(common ? g_ciMeleeLastKillAt : g_siMeleeLastKillAt) = 0;
	}
}

static bool PickFeedbackPreviewMedia(const DlcStyle* style, bool soundOnly, DlcFx* out) {
	if (!style) return false;
	const auto usable = [soundOnly](const DlcFx& fx) {
		return soundOnly ? fx.sound[0] || fx.soundExtraCount > 0
			: fx.overlay[0] || fx.overlaySequence || fx.particle[0] || fx.particleExtraCount > 0;
	};
	if (DlcResolveForStyle(style, "kill", false, false, 2, 0, out, soundOnly) && usable(*out))
		return true;
	// A picker entry may have only a headshot, grenade, or one streak slot.
	for (const DlcFx* fx : {&style->kill, &style->headshot, &style->melee, &style->grenade}) {
		if (usable(*fx)) { *out = *fx; return true; }
	}
	for (const auto& fx : style->streak) {
		if (usable(fx)) { *out = fx; return true; }
	}
	for (const auto& fx : style->meleeStreak) {
		if (usable(fx)) { *out = fx; return true; }
	}
	if (!soundOnly && usable(style->hit)) { *out = style->hit; return true; }
	return false;
}

void HitFeedbackPreviewFx(const char* channel, bool soundOnly) {
	if (g_optPauseSampling || (soundOnly ? !g_optSound : !g_optIcon)) return;
	if (!_stricmp(DlcGetSelected(channel), "off")) return;
	if (!_stricmp(channel, "si") && !(soundOnly ? g_optSiSound : g_optSiVisual)) channel = "ci";
	const DlcStyle* base = DlcFindStyle(DlcGetSelected(channel));
	DlcFx fx{};
	if (soundOnly) {
		const char* id = DlcGetSoundSelected(channel);
		if (!_stricmp(id, "off")) return;
		const DlcStyle* voice = _stricmp(id, "follow") ? DlcFindStyle(id) : nullptr;
		if (voice && _stricmp(voice->channel, channel)) voice = nullptr;
		if (!PickFeedbackPreviewMedia(voice, true, &fx) && !PickFeedbackPreviewMedia(base, true, &fx)) return;
		char sample[96]{};
		if (DlcPickSound(&fx, sample, sizeof(sample))) PlayHitSound(sample);
		return;
	}
	if (!PickFeedbackPreviewMedia(base, false, &fx)) return;
	fx.sound[0] = 0;
	fx.soundExtraCount = 0;
	ApplyDlcFx(&fx, false, 0, 0, 0, kOverlayClearMs);
}

int HitFeedbackDiagSiStreak() { return g_siStreak; }

