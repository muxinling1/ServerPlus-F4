#include "clientux/system/skeeto_idle_flashlight.h"
#include "shared/skeeto_idle_externs.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "view/skeeto_freecam_fpb.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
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

constexpr int kFCvarDevOnly = (1 << 1);
constexpr int kFCvarHidden = (1 << 4);
constexpr int kFCvarCheat = (1 << 14);
constexpr int kFCvarClientCmdCanExecute = (1 << 30);

void IdleFlashlightSettingsResetDefaults() {
	g_optClientIdleFlashlight = false;
	g_optClientIdleViewRestore = false;
	g_optClientIdlePersonRestore = false;
	g_optClientIdleWepRestore = false;
}

DWORD g_idleSwapHudQuietUntil = 0; // remote listen=0: brief HUD/vgui defer after server idle-swap
int g_idleFlashWantOn = -1;
bool g_idleFlashArmed = false;
DWORD g_idleFlashAt = 0;        // next check due (read only while armed)
DWORD g_idleFlashGiveUpAt = 0;  // stop waiting for a usable own pawn
bool g_idleFlashSent = false;   // the one legit toggle was already issued
bool g_idleFlashCmdReady = false;
bool g_idleFlashSawIdle = false; // observer/not-ours at least once after baseline
bool g_idleFlashBrightHeld = false;
static std::atomic<unsigned> g_flashSwap{0};
static std::atomic_bool g_flashReset{false};
static DWORD g_idleFlashMatchedAt = 0;
float g_idleFlashBrightSaved = 0.f;
DWORD g_idleFlashBrightAt = 0;
int g_idleFlashLive = -1;
DWORD g_idleFlashLiveAt = 0;
static std::atomic_bool g_idleFlashMuted{false};
static DWORD g_idleFlashMuteUntil = 0;
float g_idleViewAngles[3]{};
bool g_idleViewHaveSnapshot = false;
bool g_idleViewCapturePending = false;
bool g_idleViewArmed = false;
DWORD g_idleViewAt = 0;
DWORD g_idleViewGiveUpAt = 0;
DWORD g_idleViewUntil = 0;
unsigned char g_idleViewWrites = 0;
float g_idleViewLastDSnap = 0.f;
bool g_idleViewHaveLastDSnap = false;
float g_idleViewLive[3]{};      // last look while we were actually playing
bool g_idleViewHaveLive = false;
float g_idleViewBot[3]{};       // camera while observing the idle bot
bool g_idleViewHaveBot = false;
bool g_idleViewFrozen = false;     // idle started: do not overwrite the pre-idle look
bool g_idleViewWasPlaying = false; // need two consecutive playing paints before sample
int g_idleWepWant = 0;          // 1..5 = slot1..slot5; 0 = none
int g_idleWepLive = 0;
int g_idleWepLiveHandle = 0;
bool g_idleWepArmed = false;
bool g_idleWepSawIdle = false;
bool g_idleWepCmdReady = false;
DWORD g_idleWepAt = 0;
DWORD g_idleWepGiveUpAt = 0;
unsigned char g_idleWepSends = 0;

// =============================================================================
// Idle flashlight — the survivor bot that takes over while you idle (Take a Break
// or AFK timeout) often turns the flashlight on and leaves it on when you return.
// Capture your own flashlight state at the moment the bot takes over, then undo
// the bot's change once after takeover with ONE legit toggle (impulse 100).
// Event handlers publish edges. Paint samples the live baseline and owns all writes.
//
// There was also a local-server branch pinning server cvar sb_flashlight (-1/0/1).
// Removed 2026-09-15: that ConVar is registered in server.dll but no code reads it
// (no accessor call site, only its ctor and atexit dtor thunk), so it cannot change
// bot behavior. Full evidence: archive/运行日志/游戏根目录/game_root_logs_20260915/sb_flashlight_结论.md
// Do not re-add without a reproducible accessor call site in some server.dll.
// =============================================================================
static constexpr int kEfDimLight = 4;                  // EF_DIMLIGHT on the local pawn
static constexpr DWORD kIdleFlashSettleMs = 150;       // let the taken-back pawn settle
static constexpr DWORD kIdleFlashRetryMs = 100;        // re-check period while armed
static constexpr DWORD kIdleFlashWindowMs = 4000;      // remote latency needs a wider window
static constexpr DWORD kIdleFlashLiveSampleMs = 50u;

// EmitSound may run before the first Paint after an idle event. It must not
// inspect the Paint-owned restore state or keep suppressing manual clicks.
bool IdleFlashMuteActive() {
	return g_idleFlashMuted.load(std::memory_order_acquire)
		|| (g_flashSwap.load(std::memory_order_acquire) & 1);
}

static void IdleFlashlightBrightRestore(const char* why);

// Anything to undo/clear? Keeps the disabled path down to a few compares.
static bool IdleFlashlightStateLive() {
	return g_idleFlashArmed || g_idleFlashWantOn >= 0 || g_idleFlashBrightHeld;
}

void IdleFlashlightRoundBoundary() {
	g_flashSwap.store(0, std::memory_order_release);
	g_flashReset.store(true, std::memory_order_release);
}

void IdleFlashlightResetState(const char* why) {
	const bool had = IdleFlashlightStateLive();
	g_idleFlashMuted.store(false, std::memory_order_release);
	g_idleFlashMuteUntil = 0;
	g_idleFlashMatchedAt = 0;
	IdleFlashlightBrightRestore(why ? why : "reset");
	g_idleFlashWantOn = -1;
	g_idleFlashArmed = false;
	g_idleFlashAt = 0;
	g_idleFlashGiveUpAt = 0;
	g_idleFlashSent = false;
	g_idleFlashSawIdle = false;
	g_idleFlashLive = -1;
	g_idleFlashLiveAt = 0;
	if (had)
		Log("idle-flashlight: state reset [%s]", why ? why : "?");
}

// Own pawn only. -1 means "not usable right now" — never guess, because a wrong
// read here would toggle a teammate's or an observed entity's flashlight.
// requirePlaying also rejects the moment we are observing instead of playing; the
// baseline read at idle start skips it, because the engine may already be putting
// us into observing our own pawn by the time the swap event arrives.
//
// Order matters: the observer-mode check is what the post-takeover retry keeps
// hitting, so it runs BEFORE EngPlayerInfo. That keeps the whole retry path down to
// EngLocal + EntGet + one int read — no PlayerInfo fill per attempt.
static int IdleFlashlightReadOwn(bool requirePlaying) {
	if (g_offEffects < 0 || g_offEffects > 0x4000) return -1;
	if (g_localUserId <= 0) return -1;
	const int local = EngLocal();
	if (local < 1) return -1;
	void* e = EntGet(local);
	if (!EntReadable(e)) return -1;
	if (requirePlaying) {
		int obs = -1;
		if (!EntRead(e, g_offObserverMode, &obs) || obs != 0 ||
			g_dbgLocalTeam.load(std::memory_order_relaxed) != 2 ||
			g_dbgLifeState.load(std::memory_order_relaxed) != 0) return -1;
	}
	// Ownership check before acting: a read-only offset probe above is harmless on
	// a wrong entity, but toggling one would not be.
	PlayerInfo pi{};
	if (!EngPlayerInfo(local, &pi) || pi.userid != g_localUserId) return -1;
	int effects;
	return EntRead(e, g_offEffects, &effects) ? int((effects & kEfDimLight) != 0) : -1;
}

// Coalesce replacement bursts between Paint calls. Keep the idle edge when a
// remote server hands the bot back before a single frame has been drawn.
void IdleFlashlightOnSwap(const char* evName, int playerUid, int botUid) {
	if (!g_optClientIdleFlashlight || !SkeetoFeaturesOn() || !evName || g_localUserId <= 0
		|| (playerUid != g_localUserId && botUid != g_localUserId)) return;
	if (evName[0] == 'b') g_flashSwap.fetch_or(2, std::memory_order_release);
	else g_flashSwap.store(1, std::memory_order_release);
}

static void IdleFlashlightArm(DWORD now) {
	g_idleFlashArmed = true;
	g_idleFlashAt = now + kIdleFlashSettleMs;
	g_idleFlashGiveUpAt = now + kIdleFlashWindowMs;
	g_idleFlashMatchedAt = 0;
}

static void IdleFlashlightClearRestore(const char* why, int have) {
	Log("idle-flashlight: %s want=%d have=%d", why, g_idleFlashWantOn, have);
	IdleFlashlightBrightRestore(why ? why : "clear");
	g_idleFlashWantOn = -1;
	g_idleFlashArmed = false;
	g_idleFlashAt = 0;
	g_idleFlashGiveUpAt = 0;
	g_idleFlashSent = false;
	g_idleFlashSawIdle = false;
	g_idleFlashLive = have;
	g_idleFlashLiveAt = 0;
	g_idleFlashMuteUntil = GetTickCount() + 400u;
}

void IdleViewRestoreReset(const char* /*why*/) {
	g_idleViewHaveSnapshot = false;
	g_idleViewCapturePending = false;
	g_idleViewArmed = false;
	g_idleViewAt = g_idleViewGiveUpAt = g_idleViewUntil = 0;
	g_idleViewWrites = 0;
	g_idleViewHaveBot = false;
	g_idleViewHaveLastDSnap = false;
	g_idleViewFrozen = false;
	g_idleViewWasPlaying = false;
}

static bool IdleViewRestoreWanted() {
	return g_optClientIdleViewRestore;
}

static float IdleViewAbsDelta(const float* a, const float* b) {
	float dp = a[0] - b[0];
	float dy = a[1] - b[1];
	while (dy > 180.f) dy -= 360.f;
	while (dy < -180.f) dy += 360.f;
	const float ap = fabsf(dp);
	const float ay = fabsf(dy);
	return ap > ay ? ap : ay;
}

static void IdleViewCopy(float* dst, const float* src) {
	dst[0] = src[0];
	dst[1] = src[1];
	dst[2] = src[2];
}

static bool IdleViewAnglesFinite(const float* a) {
	return a && a[0] == a[0] && a[1] == a[1] && a[2] == a[2]
		&& a[0] > -90.f && a[0] < 90.f;
}

// Engine GetViewAngles during idle/spec is the spectator camera, not the
// pre-idle look. Only sample while the local pawn is actually playing.
static void IdleViewSampleLive() {
	if (!g_engine || EngLocal() <= 0) return;
	float cur[3]{};
	EngGetViewAngles(cur);
	if (!IdleViewAnglesFinite(cur)) return;
	IdleViewCopy(g_idleViewLive, cur);
	g_idleViewHaveLive = true;
}

static void IdleViewCommitLiveSnapshot() {
	if (!g_idleViewHaveLive) return;
	IdleViewCopy(g_idleViewAngles, g_idleViewLive);
	g_idleViewHaveSnapshot = true;
	g_idleViewCapturePending = false;
}

void IdleViewRestoreOnSwap(const char* evName, int playerUid, int botUid) {
	if (!IdleViewRestoreWanted() || !SkeetoFeaturesOn() || !evName) return;
	if (g_localUserId <= 0) RefreshLocalUserId();
	if (g_localUserId <= 0 || (playerUid != g_localUserId && botUid != g_localUserId)) return;
	if (evName[0] != 'b') {
		// Freeze pre-idle look. Never GetViewAngles here: may already be
		// spectator / bot aim by the time the swap event arrives.
		IdleViewCommitLiveSnapshot();
		if (!g_idleViewHaveSnapshot)
			g_idleViewCapturePending = true;
		g_idleViewFrozen = true;
		g_idleViewHaveBot = false;
		g_idleViewArmed = false;
		return;
	}
	if (!g_idleViewHaveSnapshot)
		IdleViewCommitLiveSnapshot();
	g_idleViewFrozen = true;
	const DWORD now = GetTickCount();
	g_idleViewArmed = true;
	g_idleViewAt = now + 100u;
	g_idleViewGiveUpAt = now + 2000u;
	g_idleViewUntil = now + 650u;
	g_idleViewWrites = 0;
	g_idleViewHaveLastDSnap = false;
}

static bool IdleViewRestorePlaying() {
	const int local = EngLocal();
	if (local < 1) return false;
	void* e = EntGet(local);
	if (!EntReadable(e)) return false;
	int obs;
	if (!EntRead(e, g_offObserverMode, &obs) || obs != 0) return false;
	PlayerInfo pi{};
	return EngPlayerInfo(local, &pi) && g_localUserId > 0 && pi.userid == g_localUserId;
}

// Paint owns the snapshot; events publish only a bounded transition request.
static std::atomic_int g_idlePersonRequest{0}; // 1 idle, 2 takeover
static std::atomic_bool g_idlePersonResetPending{false};
void IdlePersonRestoreReset() { g_idlePersonResetPending.store(true, std::memory_order_release); }
void IdlePersonRestoreOnSwap(const char* name, int player, int bot) {
	if (!g_optClientIdlePersonRestore || !SkeetoFeaturesOn() || g_localUserId <= 0
		|| (player != g_localUserId && bot != g_localUserId)) return;
	g_idlePersonRequest.store(name[0] == 'b' ? 2 : 1, std::memory_order_release);
}
void IdlePersonRestorePump() {
	// Paint owns the last stable live sample. Never replace it with an observer,
	// pin or stagger camera during a burst of replacement events.
	struct State {
		int live = -1, candidate = -1;
		DWORD next = 0, deadline = 0, readyAt = 0, verifyAt = 0;
		bool idle = false, armed = false, observed = false, issued = false;
		bool lastShoulder = false;
	};
	static State s;
	const int request = g_idlePersonRequest.exchange(0, std::memory_order_acq_rel);
	// A new swap must not overwrite a round reset before Paint sees it.
	if (g_idlePersonResetPending.exchange(false, std::memory_order_acq_rel)
		|| !g_optClientIdlePersonRestore || !SkeetoFeaturesOn()
		|| !g_paintInGame.load(std::memory_order_relaxed)) {
		s = {};
		return;
	}
	const DWORD now = GetTickCount();
	if (request == 1) {
		s.idle = s.live >= 0;
		s.armed = s.observed = s.issued = false;
		s.candidate = -1;
	}
	if (request == 2 && !s.armed) {
		s.idle = false;
		s.armed = s.live >= 0;
		s.candidate = -1;
		s.readyAt = s.verifyAt = 0;
		s.issued = false;
		s.deadline = now + 3000;
		Log("idle-person: takeover target=%d", s.live);
	}
	if (s.armed && (LONG)(now - s.deadline) >= 0) {
		Log("idle-person: no confirmed return target=%d", s.live);
		s = {};
	}
	if ((s.next && (LONG)(now - s.next) < 0) || EngDrawingLoading()
		|| g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)) return;
	s.next = now + 50;
	const bool playing = g_dbgLocalTeam.load(std::memory_order_relaxed) == 2
		&& g_dbgLifeState.load(std::memory_order_relaxed) == 0 && IdleViewRestorePlaying();
	if (!playing) {
		s.observed = s.idle;
		s.readyAt = s.verifyAt = 0;
		s.candidate = -1;
		return;
	}
	if (s.idle) {
		if (!s.observed) return;
		// The local pawn can return before its takeover event.
		s.idle = false;
		s.armed = true;
		s.readyAt = s.verifyAt = 0;
		s.deadline = now + 3000;
	}
	bool third = false, shoulder = false;
	// A pin or get-up animation can keep the camera outside the pawn after
	// its attacker and stagger flags clear. Only a requested shoulder view
	// can establish or confirm third person. Keep the last sample meanwhile.
	if (!SamplePlayingCamera(EntGet(EngLocal()), third, shoulder) || (third && !shoulder)) {
		s.candidate = -1;
		s.readyAt = s.verifyAt = 0;
		return;
	}
	if (!s.armed) {
		if (s.live < 0 || s.candidate == int(third)) s.live = int(third);
		s.candidate = int(third);
		return;
	}
	if (!s.readyAt) { s.readyAt = now + 100; return; }
	if ((LONG)(now - s.readyAt) < 0) return;
	if (s.issued && shoulder != s.lastShoulder && shoulder != bool(s.live)) {
		// A subsequent manual mode change takes precedence.
		s = {};
		return;
	}
	if (s.issued) s.lastShoulder = shoulder;
	if (third == bool(s.live)) {
		if (!s.verifyAt) s.verifyAt = now + 200;
		if ((LONG)(now - s.verifyAt) >= 0) {
			Log("idle-person: confirmed third=%d shoulder=%d", int(third), int(shoulder));
			s.armed = false;
			s.issued = false;
		}
		return;
	}
	s.verifyAt = 0;
	if (s.issued) return; // Never toggle twice on delayed commands or fight a forced view.
	// Native shoulder is a toggle. Normalize the flag in the same command buffer
	// when it is already set, so a stale flag cannot toggle us out of third person.
	EngClientCmdUnrestricted(!s.live ? "firstperson" :
		(shoulder ? "firstperson; thirdpersonshoulder" : "thirdpersonshoulder"));
	s.lastShoulder = shoulder;
	s.issued = true;
	Log("idle-person: requested third=%d previous=%d shoulder=%d", s.live, int(third), int(shoulder));
}

static bool IdleViewLocalObserving() {
	const int local = EngLocal();
	if (local < 1) return false;
	void* e = EntGet(local);
	if (!EntReadable(e)) return false;
	if (g_offObserverMode < 0 || g_offObserverMode > 0x4000) return false;
	const int* o = (const int*)((const uint8_t*)e + g_offObserverMode);
	return PtrCommitted(o) && *o != 0;
}

void IdleViewRestorePump() {
	if (!IdleViewRestoreWanted() || !SkeetoFeaturesOn()) {
		if (g_idleViewHaveSnapshot || g_idleViewArmed) IdleViewRestoreReset("off");
		return;
	}
	if (!g_paintInGame.load(std::memory_order_relaxed)) {
		if (g_idleViewHaveSnapshot || g_idleViewArmed) IdleViewRestoreReset("left-game");
		g_idleViewHaveLive = false;
		g_idleViewWasPlaying = false;
		g_idleViewFrozen = false;
		return;
	}
	if (!g_idleViewArmed) {
		const bool playing = IdleViewRestorePlaying();
		if (!g_idleViewFrozen) {
			if (playing) {
				if (g_idleViewWasPlaying)
					IdleViewSampleLive();
				g_idleViewWasPlaying = true;
			} else {
				g_idleViewWasPlaying = false;
			}
		}
		if (g_idleViewCapturePending && !g_idleViewFrozen && playing) {
			IdleViewSampleLive();
			IdleViewCommitLiveSnapshot();
		}
		if (g_idleViewHaveSnapshot && g_engine && IdleViewLocalObserving()) {
			EngGetViewAngles(g_idleViewBot);
			g_idleViewHaveBot = true;
		}
		return;
	}
	if (!g_idleViewHaveSnapshot) {
		IdleViewCommitLiveSnapshot();
		if (!g_idleViewHaveSnapshot) {
			const DWORD now = GetTickCount();
			if ((LONG)(now - g_idleViewGiveUpAt) >= 0)
				IdleViewRestoreReset("no snapshot");
			return;
		}
	}
	const DWORD now = GetTickCount();
	if (!IdleViewRestorePlaying()) {
		if ((LONG)(now - g_idleViewAt) < 0) return;
		g_idleViewAt = now + 100u;
		if ((LONG)(now - g_idleViewGiveUpAt) >= 0) IdleViewRestoreReset("timeout");
		return;
	}
	if (g_idleViewWrites == 0) {
		if ((LONG)(now - g_idleViewAt) < 0) return;
		EngSetViewAngles(g_idleViewAngles);
		g_idleViewWrites = 1;
		g_idleViewHaveLastDSnap = false;
		return;
	}
	if ((LONG)(now - g_idleViewUntil) >= 0) {
		IdleViewRestoreReset("restored");
		return;
	}

	float current[3]{};
	EngGetViewAngles(current);
	const float dSnap = IdleViewAbsDelta(current, g_idleViewAngles);
	if (g_idleViewHaveLastDSnap) {
		const float inc = dSnap - g_idleViewLastDSnap;
		// Gradual move away from the snapshot is mouse. Stop on same Paint.
		if (inc > 0.4f && inc < 18.f) {
			IdleViewRestoreReset("mouse");
			return;
		}
	}
	g_idleViewLastDSnap = dSnap;
	g_idleViewHaveLastDSnap = true;

	if (dSnap <= 1.f)
		return;

	const float dBot = g_idleViewHaveBot
		? IdleViewAbsDelta(current, g_idleViewBot) : 999.f;
	if (dBot <= 8.f && dSnap >= 20.f && g_idleViewWrites < 2) {
		EngSetViewAngles(g_idleViewAngles);
		++g_idleViewWrites;
		g_idleViewHaveLastDSnap = false;
		return;
	}
	if (dBot > 8.f) {
		IdleViewRestoreReset("view moved after restore");
		return;
	}
}

// Idle weapon slot: snapshot the local pawn's active slot (1=primary .. 5=pills)
// at idle start, then one/two slotN ClientCmds after takeover. No scan.
static int IdleWepSlotFromNetClass(const char* cn) {
	if (!cn || !cn[0]) return 0;
	if (strstr(cn, "Molotov") || strstr(cn, "PipeBomb") || strstr(cn, "Pipebomb")
		|| strstr(cn, "VomitJar") || strstr(cn, "Vomitjar") || strstr(cn, "Bile"))
		return 3;
	if (strstr(cn, "FirstAid") || strstr(cn, "Defibrillator") || strstr(cn, "Defib")
		|| strstr(cn, "UpgradePack") || strstr(cn, "Incendiary") || strstr(cn, "AmmoPack")
		|| strstr(cn, "Explosive"))
		return 4;
	if (strstr(cn, "PainPills") || strstr(cn, "Adrenaline"))
		return 5;
	if (strstr(cn, "Pistol") || strstr(cn, "Magnum") || strstr(cn, "Melee")
		|| strstr(cn, "melee") || strstr(cn, "Chainsaw"))
		return 2;
	if (strstr(cn, "Rifle") || strstr(cn, "SMG") || strstr(cn, "Smg") || strstr(cn, "smg")
		|| strstr(cn, "Shotgun") || strstr(cn, "Sniper") || strstr(cn, "Hunting")
		|| strstr(cn, "Launcher") || strstr(cn, "M60") || strstr(cn, "AK47")
		|| strstr(cn, "Scout") || strstr(cn, "AWP") || strstr(cn, "MP5")
		|| strstr(cn, "SG552") || strstr(cn, "Military") || strstr(cn, "Chrome")
		|| strstr(cn, "Pump") || strstr(cn, "Spas") || strstr(cn, "AutoShot")
		|| strstr(cn, "TerrorGun") || strstr(cn, "SubMachine"))
		return 1;
	return 0;
}

static bool IdleWepLocalObserving(void* e) {
	if (!e) return false;
	if (g_offObserverMode < 0 || g_offObserverMode > 0x4000) return false;
	const int* o = (const int*)((const uint8_t*)e + g_offObserverMode);
	return PtrCommitted(o) && *o != 0;
}

static bool IdleWepLocalIncap(void* e) {
	if (!e) return false;
	if (g_offIsIncapacitated < 0 || g_offIsIncapacitated > 0x4000) return false;
	const unsigned char* p = (const unsigned char*)e + g_offIsIncapacitated;
	return PtrCommitted(p) && *p != 0;
}

static int IdleWepActiveSlotFromPawn(void* e) {
	if (!EntReadable(e) || g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000)
		return 0;
	const int* ph = (const int*)((const uint8_t*)e + g_offActiveWeapon);
	if (!PtrCommitted(ph)) return 0;
	const int h = *ph;
	if (h == g_idleWepLiveHandle && g_idleWepLive > 0)
		return g_idleWepLive;
	if (h == -1 || h == 0) return 0;
	const int idx = EntIndexFromHandle(h);
	if (idx <= 0) return 0;
	const int slot = IdleWepSlotFromNetClass(EntNetClassName(idx));
	g_idleWepLiveHandle = h;
	if (slot > 0) g_idleWepLive = slot;
	return slot;
}

static int IdleWepReadOwnSlot(bool requirePlaying) {
	if (g_localUserId <= 0) return 0;
	const int local = EngLocal();
	if (local < 1) return 0;
	void* e = EntGet(local);
	if (!EntReadable(e)) return 0;
	if (requirePlaying && IdleWepLocalObserving(e)) return 0;
	PlayerInfo pi{};
	if (!EngPlayerInfo(local, &pi) || pi.userid != g_localUserId) return 0;
	return IdleWepActiveSlotFromPawn(e);
}

void IdleWepRestoreReset(const char* /*why*/) {
	g_idleWepWant = 0;
	g_idleWepArmed = false;
	g_idleWepSawIdle = false;
	g_idleWepAt = 0;
	g_idleWepGiveUpAt = 0;
	g_idleWepSends = 0;
}

void IdleWepRestoreOnSwap(const char* evName, int playerUid, int botUid) {
	if (!g_optClientIdleWepRestore || !SkeetoFeaturesOn() || !evName) return;
	if (g_localUserId <= 0) RefreshLocalUserId();
	if (g_localUserId <= 0 || (playerUid != g_localUserId && botUid != g_localUserId))
		return;
	if (evName[0] != 'b') {
		int slot = g_idleWepLive;
		if (slot <= 0) slot = IdleWepReadOwnSlot(false);
		g_idleWepWant = slot;
		g_idleWepArmed = false;
		g_idleWepSawIdle = false;
		g_idleWepSends = 0;
		g_idleWepAt = 0;
		g_idleWepGiveUpAt = 0;
		return;
	}
	if (g_idleWepWant <= 0) return;
	const DWORD now = GetTickCount();
	g_idleWepArmed = true;
	g_idleWepSends = 0;
	g_idleWepAt = now + 100u;
	g_idleWepGiveUpAt = now + 2000u;
}

static void IdleWepEnsureSlotCmd() {
	if (g_idleWepCmdReady) return;
	g_idleWepCmdReady = true;
	UnlockConCommand("slot1", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("slot2", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("slot3", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("slot4", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("slot5", 0, kFCvarClientCmdCanExecute);
}

void IdleWepRestorePump() {
	if (!g_optClientIdleWepRestore || !SkeetoFeaturesOn()) {
		if (g_idleWepWant || g_idleWepArmed) IdleWepRestoreReset("off");
		g_idleWepLive = 0;
		g_idleWepLiveHandle = 0;
		return;
	}
	if (!g_paintInGame.load(std::memory_order_relaxed)) {
		if (g_idleWepWant || g_idleWepArmed) IdleWepRestoreReset("left-game");
		g_idleWepLive = 0;
		g_idleWepLiveHandle = 0;
		return;
	}
	if (!g_idleWepArmed) {
		const int local = EngLocal();
		void* e = local > 0 ? EntGet(local) : nullptr;
		const bool playing = EntReadable(e) && !IdleWepLocalObserving(e);
		if (playing) {
			if (g_idleWepWant <= 0) {
				const int slot = IdleWepActiveSlotFromPawn(e);
				if (slot > 0)
					g_idleWepLive = slot;
			}
			if (g_idleWepWant > 0 && g_idleWepSawIdle) {
				const DWORD now = GetTickCount();
				g_idleWepArmed = true;
				g_idleWepSends = 0;
				g_idleWepAt = now + 100u;
				g_idleWepGiveUpAt = now + 2000u;
			}
		} else {
			g_idleWepSawIdle = true;
		}
		if (!g_idleWepArmed)
			return;
	}
	const DWORD now = GetTickCount();
	if ((LONG)(now - g_idleWepAt) < 0) return;
	const int local = EngLocal();
	if (local < 1) {
		g_idleWepAt = now + 100u;
		if ((LONG)(now - g_idleWepGiveUpAt) >= 0) IdleWepRestoreReset("timeout");
		return;
	}
	void* e = EntGet(local);
	if (!EntReadable(e) || IdleWepLocalObserving(e)) {
		g_idleWepAt = now + 100u;
		if ((LONG)(now - g_idleWepGiveUpAt) >= 0) IdleWepRestoreReset("timeout");
		return;
	}
	if (IdleWepLocalIncap(e) && g_idleWepWant != 2) {
		g_idleWepAt = now + 100u;
		if ((LONG)(now - g_idleWepGiveUpAt) >= 0) IdleWepRestoreReset("incap");
		return;
	}
	const int have = IdleWepReadOwnSlot(true);
	if (have == g_idleWepWant && g_idleWepWant > 0) {
		IdleWepRestoreReset("restored");
		return;
	}
	if (g_idleWepSends >= 2) {
		IdleWepRestoreReset("not converged");
		return;
	}
	if (g_idleWepWant < 1 || g_idleWepWant > 5) {
		IdleWepRestoreReset("bad slot");
		return;
	}
	IdleWepEnsureSlotCmd();
	char cmd[8]{};
	cmd[0] = 's'; cmd[1] = 'l'; cmd[2] = 'o'; cmd[3] = 't';
	cmd[4] = (char)('0' + g_idleWepWant);
	cmd[5] = 0;
	EngClientCmd(cmd);
	++g_idleWepSends;
	g_idleWepAt = now + 100u;
	Log("idle-weapon: slot%d have=%d send=%d", g_idleWepWant, have, (int)g_idleWepSends);
}

// Never follow a queued brightness command with a raw numeric poke. That can
// make the cvar look correct before the renderer receives its change callback.
static void ApplyFlashBrightness(void* var, float value) {
	constexpr auto name = "r_flashlightbrightness";
	if (!UnlockConCommand(name, kFCvarCheat | kFCvarDevOnly | kFCvarHidden, kFCvarClientCmdCanExecute)) return;
	char number[48]{}, actual[kCvarNativeTextCapacity]{};
	snprintf(number, sizeof(number), "%.9g", double(value));
	if (CvarSetNativeClientText(var, number, actual, sizeof(actual)) == CvarTextResult::Applied) return;
	char cmd[96]{};
	snprintf(cmd, sizeof(cmd), "%s %s", name, number);
	EngClientCmd(cmd);
}

// While idle the effective brightness is zero, but user settings still update
// the value that should be restored when the hold ends.
bool IdleFlashlightDeferredBrightness(float& value) {
	if (!g_idleFlashBrightHeld) return false;
	value = g_idleFlashBrightSaved;
	return true;
}

void IdleFlashlightBrightWrite(float v) {
	if (g_idleFlashBrightHeld) {
		g_idleFlashBrightSaved = v;
		return;
	}
	if (auto* var = CvarFind("r_flashlightbrightness")) ApplyFlashBrightness(var, v);
}

static void IdleFlashlightBrightRestore(const char* why) {
	if (!g_idleFlashBrightHeld) return;
	g_idleFlashBrightHeld = false;
	g_idleFlashBrightAt = 0;
	if (g_run.load(std::memory_order_relaxed)) {
		IdleFlashlightBrightWrite(g_idleFlashBrightSaved);
		Log("idle-flashlight: brightness released %.3f [%s]", double(g_idleFlashBrightSaved), why);
	}
}

static void IdleFlashlightBrightHold(DWORD now) {
	if (g_idleFlashBrightHeld && (LONG)(now - g_idleFlashBrightAt) < 0) return;
	void* var = CvarFind("r_flashlightbrightness");
	float current;
	if (!var || !CvarReadPair(var, nullptr, &current) || !std::isfinite(current)) return;
	if (!g_idleFlashBrightHeld) {
		g_idleFlashBrightSaved = current;
		g_idleFlashBrightHeld = true;
	}
	g_idleFlashBrightAt = now + 50u;
	if (current != 0.f) ApplyFlashBrightness(var, 0.f);
}

void IdleFlashlightPump() {
	if (g_flashReset.exchange(false, std::memory_order_acq_rel))
		IdleFlashlightResetState("round boundary");
	if (!g_optClientIdleFlashlight || !SkeetoFeaturesOn() || !g_paintInGame.load(std::memory_order_relaxed)) {
		if (IdleFlashlightStateLive() || g_idleFlashLive >= 0 || g_flashSwap.load() || g_idleFlashMuteUntil) {
			g_flashSwap.store(0);
			IdleFlashlightResetState("inactive");
		}
		return;
	}
	const DWORD now = GetTickCount();
	if (g_idleFlashMuteUntil && (LONG)(now - g_idleFlashMuteUntil) >= 0) {
		g_idleFlashMuted.store(false, std::memory_order_release);
		g_idleFlashMuteUntil = 0;
	}
	const unsigned swap = g_flashSwap.exchange(0, std::memory_order_acq_rel);
	if (swap & 1) {
		// Keep the first baseline through duplicate events and a rapid re-idle.
		if (g_idleFlashWantOn < 0) {
			g_idleFlashWantOn = g_idleFlashLive >= 0 ? g_idleFlashLive : IdleFlashlightReadOwn(false);
			g_idleFlashLive = -1;
			Log("idle-flashlight: baseline want=%d", g_idleFlashWantOn);
		}
		g_idleFlashMuted.store(g_idleFlashWantOn >= 0, std::memory_order_release);
		g_idleFlashMuteUntil = 0;
		g_idleFlashArmed = g_idleFlashSawIdle = g_idleFlashSent = false;
		g_idleFlashAt = 0;
	}
	if (g_idleFlashWantOn < 0) {
		if (!g_idleFlashLiveAt || (LONG)(now - g_idleFlashLiveAt) >= 0) {
			g_idleFlashLiveAt = now + kIdleFlashLiveSampleMs;
			const int live = IdleFlashlightReadOwn(true);
			if (live >= 0) g_idleFlashLive = live;
		}
		return;
	}
	if ((swap & 2) && !g_idleFlashArmed) IdleFlashlightArm(now);
	if (g_idleFlashWantOn == 0) IdleFlashlightBrightHold(now);
	if (g_idleFlashAt && (LONG)(now - g_idleFlashAt) < 0) return;
	g_idleFlashAt = now + kIdleFlashRetryMs;
	const int on = IdleFlashlightReadOwn(true);
	if (!g_idleFlashArmed) {
		if (on < 0) g_idleFlashSawIdle = true;
		else if (g_idleFlashSawIdle) IdleFlashlightArm(now);
		return;
	}
	if ((LONG)(now - g_idleFlashGiveUpAt) >= 0) {
		IdleFlashlightClearRestore(on < 0 ? "no owner" : "timeout", on);
		return;
	}
	if (on < 0 || on != g_idleFlashWantOn) g_idleFlashMatchedAt = 0;
	if (on < 0) return;
	if (on == g_idleFlashWantOn) {
		// A remote client can see the old OFF bit before the bot's ON bit arrives.
		// Require consecutive matching samples, including after the one impulse.
		if (on == 0) {
			if (!g_idleFlashMatchedAt) g_idleFlashMatchedAt = now;
			const DWORD stableMs = g_idleFlashSent ? 100u : 400u;
			if (now - g_idleFlashMatchedAt < stableMs) return;
		}
		IdleFlashlightClearRestore("confirmed", on);
		return;
	}
	if (g_idleFlashSent) return;
	if (!g_idleFlashCmdReady) {
		g_idleFlashCmdReady = true;
		UnlockConCommand("impulse", 0, kFCvarClientCmdCanExecute);
	}
	g_idleFlashSent = true;
	g_idleFlashAt = now + kIdleFlashRetryMs;
	EngClientCmd("impulse 100");
	Log("idle-flashlight: one toggle want=%d have=%d", g_idleFlashWantOn, on);
}

static void IdleSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_idle_flashlight=%d\n", g_optClientIdleFlashlight ? 1 : 0);
	fprintf(f, "client_idle_view_restore=%d\n", g_optClientIdleViewRestore ? 1 : 0);
	fprintf(f, "client_idle_person_restore=%d\n", g_optClientIdlePersonRestore ? 1 : 0);
	fprintf(f, "client_idle_weapon_restore=%d\n", g_optClientIdleWepRestore ? 1 : 0);
}
static void IdleSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "client_idle_flashlight") && sscanf(value, "%d", &v) == 1)
		g_optClientIdleFlashlight = v != 0;
	else if (!_stricmp(key, "client_idle_view_restore") && sscanf(value, "%d", &v) == 1)
		g_optClientIdleViewRestore = v != 0;
	else if (!_stricmp(key, "client_idle_person_restore") && sscanf(value, "%d", &v) == 1)
		g_optClientIdlePersonRestore = v != 0;
	else if (!_stricmp(key, "client_idle_weapon_restore") && sscanf(value, "%d", &v) == 1)
		g_optClientIdleWepRestore = v != 0;
}
struct IdleSettingsReg {
	IdleSettingsReg() {
		SkeetoSettingsRegister({ "idle_flashlight", &IdleSettingsSave, &IdleSettingsLoad, &IdleFlashlightSettingsResetDefaults });
	}
};
static IdleSettingsReg g_idleSettingsReg;
