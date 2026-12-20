#include "clientux/system/skeeto_dsp_lock.h"
#include "bus/skeeto_proxy_bridge.h"
#include "settings/skeeto_settings_registry.h"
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

enum : int {
	kFCvarDevOnly = (1 << 1),
	kFCvarHidden = (1 << 4),
	kFCvarCheat = (1 << 14),
};


// DSP lock / hearing optimization.
// Included once from skeeto_proxy.cpp. Same TU; see proxy-decomposition.md.

// =============================================================================
// DSP lock (优化听声辨位). dsp_volume 0 kills reverb/echo, but L4D2's client-side
// C_SoundscapeSystem (client.dll, c_soundscape.cpp) re-applies the soundscape's own
// dsp_volume through IConVar::SetValue(float) every time a soundscape activates, so a
// one-shot console write / keybind never sticks.
// Instead of re-issuing the command on a timer, block that write at the cvar class: the
// writer enters through the IConVar subobject vtable ([ConVar+0x18] then slot +8), so we
// replace that slot and force 0 only for the dsp_volume object; every other cvar forwards
// untouched. No hook on the soundscape path, no per-frame work, no polling.
// Slot identity: the dsp_volume soundscape handler loads *(ConVar+0x18) and calls [+8],
// while the dsp_player handler in the same dispatcher calls [+0xc] — i.e. +8 is
// SetValue(float) and +0xc is SetValue(int). Evidence: archive/运行日志/游戏根目录/game_root_logs_20260915.
// Sub-option dsp_off (engine.dll, 0x1046E990, FCVAR_CHEAT 0x4000) has no known re-writer,
// so it gets no slot: it is only forced once while the sub-option is on.
// Forcing a value goes through the ConVar's own SetValue(float) (see DspLockWriteVal), not
// a raw memory poke: only that path also updates the string form the console prints and
// runs change callbacks. dsp_volume carries no cheat flag, so it needs no flag handling at
// all; dsp_off is FCVAR_CHEAT, so its flags are cleared for the instant of our own call.
// The slot is not the whole story: a soundscape change can still move the value through a
// write path we never replaced, and the name can resolve to a different ConVar after a
// level load. DspLockVerify covers both a few times per second (re-target + re-assert) and
// is capped so it can never turn into an endless reinstall loop. Observed in game: the
// value occasionally flips to 0.8 on an indoor/outdoor change and is corrected at once.
// =============================================================================
static constexpr int kDspLockMaxTries = 6;
static constexpr int kDspLockMaxRetargets = 16;  // bound on the safety net's reinstall loop
static constexpr int kDspLockVolume = 0;  // dsp_volume: also clamped at the vtable slot
static constexpr int kDspLockOff = 1;     // dsp_off: value only, no known writer to block
static constexpr int kDspLockMaxTargets = 2;

struct DspLockTarget {
	const char* name;
	void* var;     // ConVar*
	void* setFn;   // that object's own ConVar::SetValue(float) — never our hook
	float want;    // value forced while the option (or sub-option) is on
	bool savedOk;  // pre-lock value captured, handed back when the option goes off
	int savedN;
	float savedF;
};

static DspLockTarget g_dspLockTgt[kDspLockMaxTargets]{};
static bool g_dspLockOffForced = false;  // the dsp_off row is currently forced
static void** g_dspLockSlot = nullptr;   // &vt[2] of the dsp_volume IConVar subobject
static void* g_dspLockOrig = nullptr;    // original SetValue(float)
static bool g_dspLockApplied = false;    // that slot points at our hook
static bool g_dspLockOffReady = false;   // dsp_off resolved: the sub-option can act
static bool g_dspLockOffWarned = false;
static DWORD g_dspLockNextTryAt = 0;
static DWORD g_dspLockVerifyAt = 0;      // safety-net re-assert throttle
static unsigned char g_dspLockReasserts = 0;
static unsigned char g_dspLockRetargets = 0;
static bool g_dspLockRetargetWarned = false;
static unsigned char g_dspLockFixLogs = 0;  // bounded log budget for write-path anomalies
static unsigned char g_dspLockTries = 0;
static unsigned char g_dspLockClamps = 0;  // bounded proof-of-work log budget

static void __fastcall Hooked_DspSetValue(void* ecx, void* edx, float value) {
	(void)edx;
	const DspLockTarget& t = g_dspLockTgt[kDspLockVolume];
	if (ecx && t.var && ecx == (void*)((uint8_t*)t.var + 0x18)) {
		// Bounded proof: without this the feature is silent and can only be judged by
		// ear. Only the first few clamps are logged.
		if (g_dspLockClamps < 4) {
			++g_dspLockClamps;
			Log("dsp-lock: clamped dsp_volume write %.3f -> %.3f",
				(double)value, (double)t.want);
		}
		value = t.want;
	}
	auto fn = (void(__thiscall*)(void*, float))g_dspLockOrig;
	if (fn) fn(ecx, value);
}

// Write one target's value through the cvar's OWN ConVar::SetValue(float) (the pointer we
// captured before hooking, or the same slot of that object's class). That is the engine's
// own path: it updates m_fValue/m_nValue and the string form the console prints, and runs
// any change callback — a raw memory poke does none of that, which is how a "successful"
// write can still leave the console showing the old value.
// A cheat-flagged cvar (dsp_off) is refused by that path while sv_cheats is 0, so the
// judging flags are cleared for the duration of our own call and put back right after.
static void DspLockWriteVal(const DspLockTarget& t, float v) {
	if (!t.var || !t.setFn || !PtrCommitted(t.var)) return;
	const int flags = CvarFlagsOf(t.var);
	const int clear = kFCvarCheat | kFCvarDevOnly | kFCvarHidden;
	const bool masked = (flags & clear) != 0;
	if (masked) CvarWriteFlags(t.var, flags & ~clear);
	((void(__thiscall*)(void*, float))t.setFn)((void*)((uint8_t*)t.var + 0x18), v);
	if (masked) CvarWriteFlags(t.var, flags);
	// Verify on the edge only, and never log unconditionally: this is also the path the
	// 250 ms safety net uses, so an unbounded line here would spam while a writer fights
	// us. Callers log the install / sub-option / re-assert edges themselves.
	int n = 0;
	float got = 0.f;
	if (!CvarReadPair(t.var, &n, &got) || got == v) return;
	const float left = got;  // what the engine's own setter left behind
	// Fallback = the 强制 Cvar page's direct memory poke, for the case where the engine's
	// own setter refuses or does not take (bounds, cheat state, another hook in front).
	CvarPokeFloatValue(t.var, v);
	if (g_dspLockFixLogs < 8) {
		++g_dspLockFixLogs;
		float after = 0.f;
		const bool ok = CvarReadPair(t.var, &n, &after) && after == v;
		Log("dsp-lock: %s setter left %.3f, poked %.3f %s",
			t.name, (double)left, (double)v, ok ? "ok" : "FAILED");
	}
}

static void DspLockRestore(const char* why, bool restoreValues);

// Safety net for everything the slot hook cannot see. Two ways this feature can lose the
// value while the option stays on: (a) something writes the cvar through a path that is
// not the IConVar slot we replaced — another overload, the primary vtable, a config exec,
// which is what an indoor/outdoor soundscape change does — and (b) the object behind the
// name can change, because the resolver returns whatever the name hashes to first and that
// order is not ours to control. So: a few times per second re-resolve both names, re-target
// the lock when the object moved, and put the values back when they drifted. In the healthy
// case this only reads memory; the force-Cvar style write is the backstop.
static void DspLockVerify() {
	const DWORD now = GetTickCount();
	if (g_dspLockVerifyAt && (LONG)(now - g_dspLockVerifyAt) < 0) return;
	g_dspLockVerifyAt = now + 250;

	// (b) Same name, possibly a different ConVar now.
	void* volNow = CvarFind(g_dspLockTgt[kDspLockVolume].name);
	void* offNow = CvarFind(g_dspLockTgt[kDspLockOff].name);
	if ((volNow && volNow != g_dspLockTgt[kDspLockVolume].var)
		|| (offNow && offNow != g_dspLockTgt[kDspLockOff].var)) {
		if (g_dspLockRetargets >= kDspLockMaxRetargets) {
			// Self-terminating: a name that keeps resolving elsewhere must not turn into
			// an endless unhook/rehook loop. Keep the current lock and say so once.
			if (!g_dspLockRetargetWarned) {
				g_dspLockRetargetWarned = true;
				Log("dsp-lock: WARN cvar keeps resolving elsewhere, re-targeting stopped");
			}
			return;
		}
		++g_dspLockRetargets;
		if (g_dspLockRetargets <= 4)
			Log("dsp-lock: cvar object moved, re-targeting (vol=%p off=%p)", volNow, offNow);
		// Restore clears the state and re-arms the install, which runs on the next Paint.
		DspLockRestore("retarget", true);
		return;
	}

	// (a) Value drift: a write that never reached the slot hook.
	int n = 0;
	float f = 0.f;
	DspLockTarget& vol = g_dspLockTgt[kDspLockVolume];
	if (vol.var && CvarReadPair(vol.var, &n, &f) && f != vol.want) {
		if (g_dspLockReasserts < 8) {
			++g_dspLockReasserts;
			Log("dsp-lock: re-assert dsp_volume %.3f -> %.3f", (double)f, (double)vol.want);
		}
		DspLockWriteVal(vol, vol.want);
	}
	if (!g_dspLockOffForced) return;
	DspLockTarget& off = g_dspLockTgt[kDspLockOff];
	if (off.var && CvarReadPair(off.var, &n, &f) && f != off.want) {
		if (g_dspLockReasserts < 8) {
			++g_dspLockReasserts;
			Log("dsp-lock: re-assert dsp_off %.3f -> %.3f", (double)f, (double)off.want);
		}
		DspLockWriteVal(off, off.want);
	}
}

// Restore the slot FIRST, then hand the cvars back: with the slot still patched our own
// restore write would be clamped straight back to `want`.
// `restoreValues` is false on the shutdown path: the slot must never be left pointing
// into this module across unload, but the worker must not poke cvar memory either — the
// engine has already written config.cfg by then, so the values do not matter anymore.
static void DspLockRestore(const char* why, bool restoreValues) {
	DspLockTarget saved[kDspLockMaxTargets];
	for (int i = 0; i < kDspLockMaxTargets; ++i) saved[i] = g_dspLockTgt[i];
	if (g_dspLockSlot && g_dspLockOrig) {
		void* prev = nullptr;
		if (VtProtectWrite(g_dspLockSlot, g_dspLockOrig, &prev))
			Log("dsp-lock: off, SetValue(float) slot restored [%s]", why ? why : "?");
		else
			Log("dsp-lock: WARN slot restore failed [%s]", why ? why : "?");
	}
	g_dspLockSlot = nullptr;
	g_dspLockOrig = nullptr;
	g_dspLockApplied = false;
	g_dspLockOffForced = false;
	g_dspLockOffReady = false;
	g_dspLockOffWarned = false;
	g_dspLockNextTryAt = 0;
	g_dspLockTries = 0;
	// A fresh lock lifetime starts whenever this was not the safety net re-targeting
	// itself; the counter must survive a re-target or its cap would never apply.
	if (!why || strcmp(why, "retarget") != 0) {
		g_dspLockRetargets = 0;
		g_dspLockRetargetWarned = false;
	}
	// Hand the cvars back their pre-lock values. Direct memory writes only, so this needs
	// no engine call; a row we never forced writes back the value we captured (a no-op).
	if (restoreValues) {
		for (int i = 0; i < kDspLockMaxTargets; ++i) {
			if (saved[i].var && saved[i].savedOk)
				DspLockWriteVal(saved[i], saved[i].savedF);
		}
	}
	for (int i = 0; i < kDspLockMaxTargets; ++i) g_dspLockTgt[i] = DspLockTarget{};
}

// Sub-option edge. Called straight from the menu handler (Paint/game thread), so there is
// no per-frame work at all: the value moves when [4] is toggled, and the install forces it
// when the sub-option was already on at load time.
void DspLockApplyOff(bool on) {
	DspLockTarget& t = g_dspLockTgt[kDspLockOff];
	if (!t.var || !t.setFn) return;
	if (on && !g_dspLockOffReady) {
		if (!g_dspLockOffWarned) {
			g_dspLockOffWarned = true;
			Log("dsp-lock: WARN dsp_off unresolved, sub-option inactive");
		}
		return;
	}
	if (on == g_dspLockOffForced) return;
	g_dspLockOffForced = on;
	if (on) {
		DspLockWriteVal(t, t.want);
		Log("dsp-lock: dsp_off forced %.3f (sub-option on)", (double)t.want);
	} else {
		const float back = t.savedOk ? t.savedF : 0.0f;
		DspLockWriteVal(t, back);
		Log("dsp-lock: dsp_off restored to %.3f (sub-option off)", (double)back);
	}
}

// Menu readout only (2 Hz cache; the menu paints in two passes). -1 = unknown/unreadable.
static float g_dspLockShowVol = -1.f;
static float g_dspLockShowOff = -1.f;
static DWORD g_dspLockShowAt = 0;

static bool DspLockReadBack(int idx, float* out) {
	const DspLockTarget& t = g_dspLockTgt[idx];
	if (!out || !t.var) return false;
	int n = 0;
	float f = 0.f;
	if (!CvarReadPair(t.var, &n, &f)) return false;
	*out = f;
	return true;
}

// The menu asks before this module's globals are in scope, so the 2 Hz refresh lives
// behind these two entry points instead of in the menu.
static bool DspLockShowValue(int idx, float* out) {
	const DWORD now = GetTickCount();
	if (!g_dspLockShowAt || (LONG)(now - g_dspLockShowAt) >= 0) {
		g_dspLockShowAt = now + 500;
		g_dspLockShowVol = -1.f;
		g_dspLockShowOff = -1.f;
		float f = 0.f;
		if (DspLockReadBack(kDspLockVolume, &f)) g_dspLockShowVol = f;
		if (DspLockReadBack(kDspLockOff, &f)) g_dspLockShowOff = f;
	}
	if (!out) return false;
	const float v = (idx == kDspLockOff) ? g_dspLockShowOff : g_dspLockShowVol;
	if (v < 0.f) return false;
	*out = v;
	return true;
}

bool DspLockShowVolume(float* out) { return DspLockShowValue(kDspLockVolume, out); }
bool DspLockShowOff(float* out) { return DspLockShowValue(kDspLockOff, out); }

// Bounded install: the cvars have to be registered first, so retry at 1 Hz for a few
// seconds and then fail closed (the option can look on while doing nothing, and the log
// says why). Once installed the steady state is one pointer compare per Paint.
void DspLockPump() {
	// Distinct reasons in the log: "opt-off" is the user's switch, "policy-off" is the
	// sv_pure mod-ban purge (SkeetoFeaturesOn), "not-running" is engine teardown. All of
	// them hand the cvars back, which is why the value returns to 0.8 in those states.
	const char* why = nullptr;
	bool restoreValues = true;
	if (!g_run.load(std::memory_order_relaxed)) {
		why = "not-running";
		restoreValues = false;
	} else if (!g_optClientDspLock) {
		why = "opt-off";
	} else if (!SkeetoFeaturesOn()) {
		why = "policy-off";
	}
	if (why) {
		if (g_dspLockApplied || g_dspLockSlot || g_dspLockTgt[kDspLockVolume].var)
			DspLockRestore(why, restoreValues);
		return;
	}
	if (g_dspLockApplied) {
		DspLockVerify();
		return;
	}
	const DWORD now = GetTickCount();
	if (g_dspLockNextTryAt && (LONG)(now - g_dspLockNextTryAt) < 0) return;
	if (g_dspLockTries >= kDspLockMaxTries) return;
	g_dspLockNextTryAt = now + 1000;
	++g_dspLockTries;

	// dsp_off is resolved even while the sub-option is off, so [2] can act immediately
	// instead of waiting for a reinstall.
	static const char* const kNames[kDspLockMaxTargets] = { "dsp_volume", "dsp_off" };
	static const float kWant[kDspLockMaxTargets] = { 0.0f, 1.0f };
	for (int i = 0; i < kDspLockMaxTargets; ++i) {
		DspLockTarget& t = g_dspLockTgt[i];
		t = DspLockTarget{};
		t.name = kNames[i];
		t.want = kWant[i];
		t.var = CvarFind(kNames[i]);
		if (t.var && PtrCommitted((uint8_t*)t.var + 0x18 + sizeof(void*))) {
			// +0x18 is the IConVar subobject, +8 its SetValue(float) (see banner).
			void** vt = *(void***)((uint8_t*)t.var + 0x18);
			if (vt && PtrCommitted(vt + 2) && IsExec(vt[2]))
				t.setFn = vt[2];
		}
		t.savedOk = t.var && CvarReadPair(t.var, &t.savedN, &t.savedF);
	}
	DspLockTarget& vol = g_dspLockTgt[kDspLockVolume];
	g_dspLockOffReady = g_dspLockTgt[kDspLockOff].setFn != nullptr;
	if (!vol.var || !vol.setFn) return;
	void** vt = *(void***)((uint8_t*)vol.var + 0x18);
	if (!vt || !PtrCommitted(vt + 2)) return;
	void* orig = vt[2];
	if (!orig || !IsExec(orig)) return;
	// Publish our state BEFORE the slot starts pointing at us: another thread may call
	// SetValue between these two steps, and it must find a valid g_dspLockOrig or its
	// write would be silently dropped.
	g_dspLockSlot = &vt[2];
	g_dspLockOrig = orig;
	void* prev = nullptr;
	if (!VtProtectWrite(&vt[2], (void*)&Hooked_DspSetValue, &prev) || prev != orig) {
		// Someone else owned the slot: put their pointer back, never ours.
		if (prev && prev != orig) {
			void* other = nullptr;
			VtProtectWrite(&vt[2], prev, &other);
		}
		g_dspLockSlot = nullptr;
		g_dspLockOrig = nullptr;
		return;
	}
	g_dspLockApplied = true;
	g_dspLockClamps = 0;
	// Force the current value down once; every later write is blocked at the slot.
	DspLockWriteVal(vol, vol.want);
	Log("dsp-lock: on dsp_volume var=%p slot=%p orig=%p want=%.3f was=%.3f tries=%u",
		vol.var, (void*)g_dspLockSlot, orig, (double)vol.want, (double)vol.savedF,
		(unsigned)g_dspLockTries);
	if (g_optClientDspOff)
		DspLockApplyOff(true);  // warns once by itself when dsp_off did not resolve
}


void DspLockSettingsResetDefaults() {
	g_optClientDspLock = false;
	g_optClientDspOff = false;
}

static void DspLockSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_dsp_lock=%d\n", g_optClientDspLock ? 1 : 0);
	fprintf(f, "client_dsp_off=%d\n", g_optClientDspOff ? 1 : 0);
}
static void DspLockSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "client_dsp_lock") && sscanf(value, "%d", &v) == 1)
		g_optClientDspLock = v != 0;
	else if (!_stricmp(key, "client_dsp_off") && sscanf(value, "%d", &v) == 1)
		g_optClientDspOff = v != 0;
}
struct DspLockSettingsReg {
	DspLockSettingsReg() {
		SkeetoSettingsRegister({ "dsp_lock", &DspLockSettingsSave, &DspLockSettingsLoad, &DspLockSettingsResetDefaults });
	}
};
static DspLockSettingsReg g_dspLockSettingsReg;
