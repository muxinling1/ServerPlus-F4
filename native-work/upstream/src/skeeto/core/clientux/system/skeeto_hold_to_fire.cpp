#include "hud/ammo/skeeto_weapon_capacity.h"
#include "clientux/system/skeeto_hold_to_fire.h"
#include "menu/pages/skeeto_hold_to_fire_menu.h"
#include "platform/skeeto_source_keys.h"
#include "clientux/system/skeeto_hold_to_fire_externs.h"
#include "clientux/system/skeeto_netvars.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "hud/satellite/skeeto_hud.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cstdint>

void HoldSemiSettingsResetDefaults() {
	g_optClientHoldSemiFire = false;
	g_optClientHoldSemiAac = false;
	g_holdSemiRate = kHoldSemiRateDefault;
	g_optShotgunReloadPump = false;
	g_optShotgunReloadAuto = false;
}

static constexpr int kHoldSemiRateCount = 6;
static constexpr DWORD kHoldSemiRateBase[kHoldSemiRateCount] = { 50, 90, 130, 160, 200, 250 };
static constexpr DWORD kHoldSemiRateSpan[kHoldSemiRateCount] = { 10, 20, 40, 40, 60, 50 };

// =============================================================================
// Hold-to-fire for semi-auto weapons (pistol incl. dual, magnum, hunting rifle,
// military sniper, shotguns, grenade launcher). The shipped mechanism is a mouse macro
// (see below): while the player physically holds primary attack, real mouse button
// events are synthesized, so the weapon sees the release/press edges it needs and its own
// cooldown sets the real rate. No CUserCmd write and no ClientMode hook: the earlier
// command-shaping CreateMove approach was never installed and has been removed.
// =============================================================================
static constexpr unsigned kHoldSemiInAttack = 0x1u;   // IN_ATTACK (m_nButtons bit)

// Whitelist, shaped like the field-proven HUD weapon-family test: the entity's netclass name
// first, the model path second. These are family tests, not exact-string tests, because the
// class name these entities actually carry is not always the weapon script name (an exact
// "weapon_pistol" comparison silently matched nothing in game). Families are ordered magnum ->
// hunting -> military -> pistol because "weapon_pistol_magnum" also contains "pistol".
// Scout, AWP, melee and throwables match none of the four families, so they stay untouched.
static bool HoldSemiNameAllowed(const char* s) {
	if (!s || !s[0]) return false;
	char low[128];
	size_t n = 0;
	for (; s[n] && n + 1 < sizeof(low); ++n) {
		const char c = s[n];
		low[n] = (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
	}
	low[n] = 0;
	if (strstr(low, "magnum")) return true;
	if (strstr(low, "hunting") || strstr(low, "hunt_rifle")) return true;
	if (strstr(low, "military")) return true;
	if (strstr(low, "pistol")) return true;
	return false;
}

static int g_holdSemiKindSeen = TW_None;   // last classifier result, used by the auto-reload gate

// 0 = unknown, 1 = fires once per press (semi-auto / bolt-action / single shot), 2 = identified as
// something else. Kind resolution is the HUD's field-proven classifier, so the weapon list lives in
// exactly one place; the class-name test only widens the accepted set for guns it does not classify,
// and it can never accept a hold-action item such as a medkit.
static int HoldSemiWeaponState() {
	g_holdSemiKindSeen = TW_None;
	if (g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000) return 0;
	const int local = EngLocal();
	if (local < 1) return 0;
	void* me = EntGet(local);
	if (!EntReadable(me)) return 0;
	const int* ph = (const int*)((const uint8_t*)me + g_offActiveWeapon);
	if (!PtrCommitted(ph)) return 0;
	const int idx = EntIndexFromHandle(*ph);
	if (idx <= 0 || idx >= 2048) return 0;
	const char* cn = EntNetClassName(idx);
	if (!cn || !cn[0]) return 0;
	const int kind = TeamHudWepKindCorrected(idx, cn);
	g_holdSemiKindSeen = kind;
	// Pistols, the magnum, all four shotguns, the rifles that fire once per press, and the grenade
	// launcher. Full-auto weapons, melee, throwables and hold-action items (medkit, defib, fuel) stay
	// out of the set, which is exactly what keeps their normal behaviour intact.
	if (kind == TW_Pistol || kind == TW_Magnum
		|| kind == TW_Pump || kind == TW_Chrome || kind == TW_Auto || kind == TW_Spas
		|| kind == TW_Hunt || kind == TW_Mil || kind == TW_Scout || kind == TW_Awp
		|| kind == TW_GL)
		return 1;
	if (kind != TW_None) return 2;
	if (HoldSemiNameAllowed(cn) || TeamHudIsHuntRifle(cn)) return 1;
	const char* md = WeaponEntModelNameDirect(idx);
	if (md && md[0] && HoldSemiNameAllowed(md)) return 1;
	return 2;
}

// Three-state identity of the active weapon: 0 unknown, 1 fires once per press, 2 identified other.

// Macro mechanism (the shipped one): synthesize real mouse button events while the player holds
// primary attack. This is exactly what a hardware mouse macro does, and the engine treats injected
// input as real input, so it does not depend on any CUserCmd offset, on the ClientMode slot, or on
// the engine's input state being writable from a console command — all three were tried and none of
// them produced a press edge on this build. A cycle is long enough for the synthetic press to
// survive at least one client frame, and the weapon's own firing interval still sets the real rate.
// -----------------------------------------------------------------------------
static constexpr DWORD kHoldSemiCheckMs = 60;   // weapon identity re-check cadence
static constexpr DWORD kHoldSemiMacroUpMs = 16;       // synthetic release window per cycle
static constexpr DWORD kHoldSemiAacDownMs = 150;
static constexpr DWORD kHoldSemiAacUpMs = 48;
DWORD HoldSemiCycleBaseMs() {
	const DWORD base = kHoldSemiRateBase[g_holdSemiRate];
	return g_optClientHoldSemiAac && base < kHoldSemiAacDownMs ? kHoldSemiAacDownMs : base;
}
DWORD HoldSemiReleaseMs() {
	return g_optClientHoldSemiAac ? kHoldSemiAacUpMs : kHoldSemiMacroUpMs;
}
// The cadence table lives next to the option declaration; the press floor equals the current base, so an
// abort/re-arm cycle can never push the edge count above one press per base.
static DWORD g_holdSemiNextCycle = 0;
static DWORD g_holdSemiLastPressAt = 0;
static bool g_holdSemiAacSession = false; // sampled physical hold, reset through all stop gates
static unsigned g_holdSemiJitter = 0x2545F491u;

void ClampHoldSemiRate() {
	if (g_holdSemiRate < 0) g_holdSemiRate = 0;
	if (g_holdSemiRate >= kHoldSemiRateCount) g_holdSemiRate = kHoldSemiRateCount - 1;
}

// Cheap xorshift: no CRT rand on the engine's frame path, and never the same cadence twice.
static DWORD HoldSemiNextCycleMs() {
	g_holdSemiJitter ^= g_holdSemiJitter << 13;
	g_holdSemiJitter ^= g_holdSemiJitter >> 17;
	g_holdSemiJitter ^= g_holdSemiJitter << 5;
	const int r = g_holdSemiRate;
	const DWORD span = kHoldSemiRateSpan[r];
	return HoldSemiCycleBaseMs() + (span ? (g_holdSemiJitter % (span + 1)) : 0);
}
static DWORD g_holdSemiMacroUpAt = 0;
static DWORD g_holdSemiMacroDownAt = 0;
static bool g_holdSemiMacroUp = false;     // our synthetic release is currently in effect
static std::atomic_bool g_holdSemiInjectedDown{false}; // owner thread also releases it at shutdown
// Only actual synthetic input edges take this lock, never the per-Paint gate.
// Serializes a final release with an in-flight SendInput; the hook callback never locks.
static SRWLOCK g_holdSemiInputLock = SRWLOCK_INIT;
static unsigned g_holdSemiClicks = 0;      // synthetic presses issued
static unsigned g_holdSemiClickFails = 0;  // SendInput refusals
static DWORD g_holdSemiCheckAt = 0;
static int g_holdSemiWeaponState = -1;     // last tri-state identity result, shown in the menu
static bool g_holdSemiUiGate = false;      // menu / game UI gate, shown in the menu
static wchar_t g_holdSemiStatus[160] = L"off";
static DWORD g_holdSemiStatusAt = 0;

// Held-attack source. The client's own m_nButtons is not guaranteed to be maintained for the
// local pawn, so the physical button is an equal, independent signal: neither one gates the
// other, and a missing offset can no longer disable the feature on its own. Memory reads only.
static bool HoldSemiPlayerHoldingAttack(int* widxOut) {
	if (widxOut) *widxOut = 0;
	bool held = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
	if (g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000) return held;
	const int local = EngLocal();
	if (local < 1) return held;
	void* me = EntGet(local);
	if (!EntReadable(me)) return held;
	const int* ph = (const int*)((const uint8_t*)me + g_offActiveWeapon);
	if (PtrCommitted(ph) && widxOut) *widxOut = EntIndexFromHandle(*ph);
	if (g_offHoldSemiButtons < 0 || g_offHoldSemiButtons > 0x4000) return held;
	const int* pb = (const int*)((const uint8_t*)me + g_offHoldSemiButtons);
	if (PtrCommitted(pb) && (*pb & (int)kHoldSemiInAttack) != 0) held = true;
	return held;
}

// Live stage for the menu row, so the feature can be read in game without a log. Throttled: it is
// the only place that builds a string, and it never runs on the click path.
static void HoldSemiUpdateStatus(bool active, bool holding, int widx) {
	const DWORD now = GetTickCount();
	// Only the menu row reads this string, so it is never built outside the menu.
	if (!g_menuVisible) return;
	if (g_holdSemiStatusAt && (LONG)(now - g_holdSemiStatusAt) < 250) return;
	g_holdSemiStatusAt = now;
	if (!active) {
		wcscpy_s(g_holdSemiStatus, L"off");
		return;
	}
	// widx comes from the same active-weapon handle the identity test uses and is resolved before
	// the menu gate, so this stays readable while the menu is open.
	const char* cn = (widx > 0 && widx < 2048) ? EntNetClassName(widx) : nullptr;
	swprintf_s(g_holdSemiStatus, L"hold=%d pulse=%u fail=%u ui=%d kind=%d cn=%hs",
		holding ? 1 : 0, g_holdSemiClicks, g_holdSemiClickFails,
		g_holdSemiUiGate ? 1 : 0, g_holdSemiWeaponState, (cn && cn[0]) ? cn : "-");
}

// Weapon identity is re-read on a throttle, never per frame. Display-only: nothing gates on it.
static void HoldSemiRefreshIdentity() {
	const DWORD now = GetTickCount();
	if (!g_holdSemiCheckAt || (LONG)(now - g_holdSemiCheckAt) >= (LONG)kHoldSemiCheckMs) {
		g_holdSemiCheckAt = now;
		g_holdSemiWeaponState = HoldSemiWeaponState();
	}
}

// Injection only ever happens while this process owns the foreground window, so a synthetic click
// can never land on the desktop or another application.
static bool HoldSemiCanInject() {
	const HWND fg = GetForegroundWindow();
	if (!fg) return false;
	DWORD pid = 0;
	GetWindowThreadProcessId(fg, &pid);
	return pid == GetCurrentProcessId();
}

static bool HoldSemiInjectMouse(bool down) {
	AcquireSRWLockExclusive(&g_holdSemiInputLock);
	if (down && !g_run.load(std::memory_order_acquire)) {
		ReleaseSRWLockExclusive(&g_holdSemiInputLock); return false;
	}
	INPUT in{};
	in.type = INPUT_MOUSE;
	in.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
	const bool sent = SendInput(1, &in, sizeof(INPUT)) == 1;
	if (sent) g_holdSemiInjectedDown.store(down, std::memory_order_release);
	ReleaseSRWLockExclusive(&g_holdSemiInputLock);
	return sent;
}

// Auto reload for shotguns: synthesizes a reload key edge on its own cadence. Source reads scan codes for
// keyboard input, so the scan code is what actually reaches the game (a VK-only event is ignored), and it
// is independent of the mouse, so it must not live behind the hold-to-fire session logic.
static INPUT g_holdSemiReloadInput{};
static std::atomic_bool g_holdSemiReloadDown{false};

static bool HoldSemiReloadMouseInput(const char* key, INPUT* out) {
	if (!key || !out) return false;
	out->type = INPUT_MOUSE;
	if (!_stricmp(key, "MOUSE1")) out->mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
	else if (!_stricmp(key, "MOUSE2")) out->mi.dwFlags = MOUSEEVENTF_RIGHTDOWN;
	else if (!_stricmp(key, "MOUSE3")) out->mi.dwFlags = MOUSEEVENTF_MIDDLEDOWN;
	else if (!_stricmp(key, "MOUSE4")) {
		out->mi.dwFlags = MOUSEEVENTF_XDOWN;
		out->mi.mouseData = XBUTTON1;
	} else if (!_stricmp(key, "MOUSE5")) {
		out->mi.dwFlags = MOUSEEVENTF_XDOWN;
		out->mi.mouseData = XBUTTON2;
	} else return false;
	return true;
}


static bool HoldSemiBindingDown(const char* command, WORD fallback) {
	const char* key = EngLookupBinding(command);
	WORD vk = 0;
	if (key && key[0]) {
		if (!_stricmp(key, "MOUSE1")) vk = VK_LBUTTON;
		else if (!_stricmp(key, "MOUSE2")) vk = VK_RBUTTON;
		else if (!_stricmp(key, "MOUSE3")) vk = VK_MBUTTON;
		else if (!_stricmp(key, "MOUSE4")) vk = VK_XBUTTON1;
		else if (!_stricmp(key, "MOUSE5")) vk = VK_XBUTTON2;
		else vk = SourceBindingVirtualKey(key);
	}
	if (!vk) vk = fallback;
	return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

static bool HoldSemiReloadExtendedKey(WORD vk) {
	return vk == VK_RCONTROL || vk == VK_RMENU || vk == VK_INSERT || vk == VK_DELETE
		|| vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT
		|| vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_DIVIDE;
}

static bool HoldSemiResolveReloadInput(INPUT* out) {
	if (!out) return false;
	*out = INPUT{};
	const char* key = EngLookupBinding("+reload");
	if (!key || !key[0]) return false;
	if (HoldSemiReloadMouseInput(key, out)) return true;
	const WORD vk = SourceBindingVirtualKey(key);
	if (!vk) return false;
	out->type = INPUT_KEYBOARD;
	out->ki.wVk = vk;
	out->ki.wScan = (WORD)MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
	if (!out->ki.wScan) return false;
	out->ki.dwFlags = KEYEVENTF_SCANCODE
		| ((HoldSemiReloadExtendedKey(vk) || !_stricmp(key, "KP_ENTER")) ? KEYEVENTF_EXTENDEDKEY : 0);
	return true;
}

static bool HoldSemiMakeRelease(INPUT* in) {
	if (in->type == INPUT_KEYBOARD) { in->ki.dwFlags |= KEYEVENTF_KEYUP; return true; }
	if (in->type != INPUT_MOUSE) return false;
	if (in->mi.dwFlags == MOUSEEVENTF_LEFTDOWN) in->mi.dwFlags = MOUSEEVENTF_LEFTUP;
	else if (in->mi.dwFlags == MOUSEEVENTF_RIGHTDOWN) in->mi.dwFlags = MOUSEEVENTF_RIGHTUP;
	else if (in->mi.dwFlags == MOUSEEVENTF_MIDDLEDOWN) in->mi.dwFlags = MOUSEEVENTF_MIDDLEUP;
	else if (in->mi.dwFlags == MOUSEEVENTF_XDOWN) in->mi.dwFlags = MOUSEEVENTF_XUP;
	else return false;
	return true;
}

static bool HoldSemiInjectReloadKey(bool down) {
	INPUT resolved{};
	if (down && !HoldSemiResolveReloadInput(&resolved)) return false;
	AcquireSRWLockExclusive(&g_holdSemiInputLock);
	if (down && !g_run.load(std::memory_order_acquire)) {
		ReleaseSRWLockExclusive(&g_holdSemiInputLock); return false;
	}
	if (down) g_holdSemiReloadInput = resolved;
	INPUT in = g_holdSemiReloadInput;
	const bool valid = down || HoldSemiMakeRelease(&in);
	const bool sent = valid && SendInput(1, &in, sizeof(INPUT)) == 1;
	if (sent) g_holdSemiReloadDown.store(down, std::memory_order_release);
	ReleaseSRWLockExclusive(&g_holdSemiInputLock);
	return sent;
}

static DWORD g_holdSemiReloadNextAt = 0;
static DWORD g_holdSemiReloadDownAt = 0;

static DWORD HoldSemiReloadIntervalMs() {
	g_holdSemiJitter ^= g_holdSemiJitter << 13;
	g_holdSemiJitter ^= g_holdSemiJitter >> 17;
	g_holdSemiJitter ^= g_holdSemiJitter << 5;
	return 200 + (g_holdSemiJitter % 101);   // 200-300 ms, deliberately unhurried
}

// Active weapon entity of the local pawn: the same handle path the classifier uses.
static void* HoldSemiActiveWeaponEnt() {
	if (g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000) return nullptr;
	const int local = EngLocal();
	if (local < 1) return nullptr;
	void* me = EntGet(local);
	if (!EntReadable(me)) return nullptr;
	const int* ph = (const int*)((const uint8_t*)me + g_offActiveWeapon);
	if (!PtrCommitted(ph)) return nullptr;
	const int idx = EntIndexFromHandle(*ph);
	if (idx <= 0 || idx >= 2048) return nullptr;
	void* wep = EntGet(idx);
	return EntReadable(wep) ? wep : nullptr;
}

// On-demand reload: nothing is synthesized while a reload is already running or the magazine is full.
// Unreadable weapon/netvar state fails closed so a transition can never inject against a stale weapon.
static bool HoldSemiReloadNeeded(void* wep, int kind) {
	if (!wep || g_offInReload < 0 || g_offClip1 < 0) return false;
	if (g_offInReload > 0x4000 || g_offClip1 > 0x4000) return false;
	const uint8_t* pReload = (const uint8_t*)wep + g_offInReload;
	if (!PtrCommitted(pReload)) return false;
	if (*pReload != 0) return false;
	const int* pClip = (const int*)((const uint8_t*)wep + g_offClip1);
	if (!PtrCommitted(pClip)) return false;
	const int maxClip = WeaponClipCapacity(wep, kind);
	if (maxClip > 0 && *pClip >= maxClip) return false;
	return true;
}

// Pump shotguns rely on fire-shove timing. A reload edge during either action cancels the sequence,
// so wait for current fire/shove input, the weapon fire gate and the player's shove gate to clear.
static bool HoldSemiPumpReloadActionReady(void* wep) {
	if (!wep || g_offNextPrimaryAttack < 0 || g_offNextPrimaryAttack > 0x4000) return false;
	if (HoldSemiBindingDown("+attack", VK_LBUTTON)
		|| HoldSemiBindingDown("+attack2", VK_RBUTTON))
		return false;
	const float* nextPrimary = (const float*)((const uint8_t*)wep + g_offNextPrimaryAttack);
	if (!PtrCommitted(nextPrimary)) return false;
	const float primary = *nextPrimary;
	const float now = EngClientCurTime();
	if (!(primary == primary) || !(now == now) || now <= 0.f) return false;
	if (primary > now) return false;
	const int local = EngLocal();
	void* me = local > 0 ? EntGet(local) : nullptr;
	if (EntReadable(me) && g_offNextShoveTime >= 0 && g_offNextShoveTime <= 0x4000) {
		const float* nextShove = (const float*)((const uint8_t*)me + g_offNextShoveTime);
		if (PtrCommitted(nextShove) && *nextShove == *nextShove
			&& *nextShove > now && *nextShove - now < 8.f)
			return false;
	}
	return true;
}

static void HoldSemiAutoReloadTick(bool reloadActive, DWORD now) {
	if (!reloadActive || g_holdSemiUiGate || !HoldSemiCanInject()) {
		if (g_holdSemiReloadDown) {
			HoldSemiInjectReloadKey(false);
		}
		g_holdSemiReloadNextAt = now + 200;
		return;
	}
	if (g_holdSemiReloadDown) {
		if ((LONG)(now - g_holdSemiReloadDownAt) >= 24) {   // short, but a real key edge
			HoldSemiInjectReloadKey(false);
		}
		return;
	}
	if ((LONG)(now - g_holdSemiReloadNextAt) < 0) return;
	HoldSemiWeaponState();
	const int k = g_holdSemiKindSeen;
	const bool pump = (k == TW_Pump || k == TW_Chrome);
	const bool kindOk = (g_optShotgunReloadPump && pump)
		|| (g_optShotgunReloadAuto && (k == TW_Auto || k == TW_Spas));
	void* wep = kindOk ? HoldSemiActiveWeaponEnt() : nullptr;
	if (!kindOk || !HoldSemiReloadNeeded(wep, k) || (pump && !HoldSemiPumpReloadActionReady(wep))) {
		g_holdSemiReloadNextAt = now + 200;
		return;
	}
	if (!HoldSemiInjectReloadKey(true)) {
		g_holdSemiReloadNextAt = now + 500;
		return;
	}
	g_holdSemiReloadDownAt = now;
	g_holdSemiReloadNextAt = now + HoldSemiReloadIntervalMs();
}

// Physical mouse state. Once SendInput is in play the Windows button state is no longer trustworthy:
// a synthetic press pins it down, and a real release landing inside our synthetic release window is a
// no-op. That is exactly how the first working build ended up firing with nobody holding the button.
// So the physical state comes from a low-level mouse hook, which reports every event with an injected
// flag. That hook needs a thread that pumps messages, which the game's render thread does not do, so
// it gets its own small thread created on first use. That thread touches no engine API and only ever
// stores one bool; the feature itself stays entirely on the game/Paint thread.
static std::atomic_bool g_holdSemiPhysDown{false};
std::atomic_bool g_holdSemiHookAlive{false};
static std::atomic_bool g_holdSemiHookRun{false};
static std::atomic_uint g_holdSemiHookEvents{0};
static HANDLE g_holdSemiHookThread = nullptr;
static HHOOK g_holdSemiMouseHook = nullptr;
static std::atomic<DWORD> g_holdSemiHookTid{0};

static LRESULT CALLBACK HoldSemiMouseProc(int code, WPARAM wp, LPARAM lp) {
	if (code == HC_ACTION && lp) {
		const MSLLHOOKSTRUCT* ms = (const MSLLHOOKSTRUCT*)lp;
		if ((ms->flags & LLMHF_INJECTED) == 0) {
			if (wp == WM_LBUTTONDOWN) g_holdSemiPhysDown.store(true, std::memory_order_relaxed);
			else if (wp == WM_LBUTTONUP) g_holdSemiPhysDown.store(false, std::memory_order_relaxed);
			g_holdSemiHookEvents.fetch_add(1, std::memory_order_relaxed);
		}
	}
	return CallNextHookEx(nullptr, code, wp, lp);   // never swallow input
}

void HoldSemiReleaseOwnedInput() {
	// Runs both when the hook owner ends and when only auto-reload was enabled.
	// Serialize with a press already inside SendInput, then release only ours.
	AcquireSRWLockExclusive(&g_holdSemiInputLock);
	if (g_holdSemiInjectedDown.load()) {
		if (g_holdSemiPhysDown.load()) {
			// The player's physical hold owns the button now; do not cancel it,
			// or leave synthetic ownership for a later shutdown to release.
			g_holdSemiInjectedDown.store(false);
		} else {
			INPUT up{}; up.type = INPUT_MOUSE; up.mi.dwFlags = MOUSEEVENTF_LEFTUP;
			if (SendInput(1, &up, sizeof(up)) == 1) g_holdSemiInjectedDown.store(false);
			else ++g_clientUiWaitFaults;
		}
	}
	if (g_holdSemiReloadDown.load()) {
		INPUT up = g_holdSemiReloadInput;
		if (HoldSemiMakeRelease(&up) && SendInput(1, &up, sizeof(up)) == 1) g_holdSemiReloadDown.store(false);
		else ++g_clientUiWaitFaults;
	}
	ReleaseSRWLockExclusive(&g_holdSemiInputLock);
}

static DWORD WINAPI HoldSemiHookThreadProc(void*) {
	MSG boot{};
	PeekMessageW(&boot, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
	g_holdSemiHookTid.store(GetCurrentThreadId(), std::memory_order_relaxed);
	if (!g_run.load(std::memory_order_acquire) || !g_holdSemiHookRun.load(std::memory_order_acquire)) {
		g_holdSemiHookTid.store(0, std::memory_order_release); return 0;
	}
	g_holdSemiMouseHook = SetWindowsHookExW(WH_MOUSE_LL, &HoldSemiMouseProc, nullptr, 0);
	if (!g_holdSemiMouseHook) {
		g_holdSemiHookTid.store(0, std::memory_order_relaxed);
		return 0;
	}
	g_holdSemiHookAlive.store(true, std::memory_order_relaxed);
	MSG msg;
	while (ClientUiNextMessage(&msg, g_holdSemiHookRun)) {
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
	UnhookWindowsHookEx(g_holdSemiMouseHook);
	g_holdSemiMouseHook = nullptr;
	g_holdSemiHookAlive.store(false, std::memory_order_relaxed);
	g_holdSemiHookTid.store(0, std::memory_order_relaxed);
	HoldSemiReleaseOwnedInput();
	g_holdSemiPhysDown.store(false, std::memory_order_relaxed);
	return 0;
}

static void HoldSemiEnsureHookThread() {
	if (!g_run.load(std::memory_order_acquire) || !g_clientUiStopEvent) return;
	if (g_holdSemiHookThread) {
		if (g_holdSemiHookRun.load(std::memory_order_acquire)
			|| WaitForSingleObject(g_holdSemiHookThread, 0) != WAIT_OBJECT_0) return;
		CloseHandle(g_holdSemiHookThread); g_holdSemiHookThread = nullptr;
	}
	g_holdSemiHookRun.store(true, std::memory_order_release);
	DWORD tid = 0;
	g_holdSemiHookThread = CreateThread(nullptr, 0, &HoldSemiHookThreadProc, nullptr, 0, &tid);
}

void HoldSemiRequestStop() {
	g_holdSemiHookRun.store(false, std::memory_order_release);
	const DWORD tid = g_holdSemiHookTid.load(std::memory_order_acquire);
	if (tid) PostThreadMessageW(tid, WM_QUIT, 0, 0);
}

// Closed state leaves nothing of this module running: the hook and its thread exist only while the
// option is on, and the tracked physical state is dropped with them.
void HoldSemiShutdownHookThread() {
	if (!g_holdSemiHookThread) return;
	HoldSemiRequestStop();
	// Paint never waits for this thread. Reap only after its owner has unhooked.
	if (WaitForSingleObject(g_holdSemiHookThread, 0) == WAIT_OBJECT_0) {
		CloseHandle(g_holdSemiHookThread); g_holdSemiHookThread = nullptr;
	}
	g_holdSemiHookAlive.store(false, std::memory_order_relaxed);
	g_holdSemiHookEvents.store(0, std::memory_order_relaxed);
}

// Every stop path goes through this. Nothing is ever sent unless this module actually left a synthetic
// state behind: with no press of ours outstanding it must stay completely silent, or a closed feature
// would emit a release event every frame.
static void HoldSemiMacroAbort() {
	const bool giveBack = g_holdSemiInjectedDown
		&& !g_holdSemiPhysDown.load(std::memory_order_relaxed);
	g_holdSemiMacroUp = false;
	if (!giveBack) return;
	if (!HoldSemiInjectMouse(false)) ++g_holdSemiClickFails;
}

enum class HoldSemiMountState { Unknown, OnFoot, Mounted };

static HoldSemiMountState HoldSemiReadMountState() {
	const int local = EngLocal();
	if (local < 1) return HoldSemiMountState::Unknown;
	const void* me = EntGet(local);
	uint8_t gun = 0, weapon = 0;
	const bool haveGun = EntRead(me, g_offTpsMountedGun, &gun);
	const bool haveWeapon = EntRead(me, g_offTpsMountedWeapon, &weapon);
	if (gun || weapon) return HoldSemiMountState::Mounted;
	return haveGun && haveWeapon ? HoldSemiMountState::OnFoot : HoldSemiMountState::Unknown;
}

static void HoldSemiYieldAttackToMount(bool holding) {
	// If we already sent a synthetic up, hand the still-physical hold back
	// once. Otherwise leave the player's input alone; never pulse the mount.
	if (g_holdSemiMacroUp && holding && !g_holdSemiUiGate && HoldSemiCanInject()) {
		if (!HoldSemiInjectMouse(true)) ++g_holdSemiClickFails;
	}
	HoldSemiMacroAbort();
	g_holdSemiAacSession = false;
}

void ClientUxHoldSemiPump() {
	const bool active = g_optClientHoldSemiFire && SkeetoFeaturesOn()
		&& g_run.load(std::memory_order_relaxed)
		&& g_paintInGame.load(std::memory_order_relaxed);
	const DWORD now = GetTickCount();
	// Isolation: the hook thread exists only while the option is on. Turning it off gives any synthetic
	// press back first, then tears the hook and its thread down.
	if (active) HoldSemiEnsureHookThread();
	else {
		HoldSemiMacroAbort();
		HoldSemiShutdownHookThread();
	}
	// The hook exists only for the macro: without a trustworthy physical state the macro must not run
	// at all rather than risk firing with nobody holding the button.
	const bool hookReady = g_holdSemiHookAlive.load(std::memory_order_relaxed)
		&& g_holdSemiHookEvents.load(std::memory_order_relaxed) != 0;
	const bool holding = active && hookReady
		&& g_holdSemiPhysDown.load(std::memory_order_relaxed);
	int widx = 0;
	// Only the menu row needs the active-weapon index, and only while it is visible.
	if (active && g_menuVisible) HoldSemiPlayerHoldingAttack(&widx);
	// Cheap and every frame: a stale UI gate would leave the macro disabled forever after the menu had
	// been opened once — exactly the regression this replaces. It must never live inside the throttled
	// identity refresh, which only runs while the menu is visible.
	g_holdSemiUiGate = g_menuVisible
		|| g_paintGameUiVisible.load(std::memory_order_relaxed);
	// Auto reload runs on its own branch and its own switches, so it keeps working with the hold-to-fire
	// master switch off, and the identity refresh must serve it too.
	const bool reloadActive = (g_optShotgunReloadPump || g_optShotgunReloadAuto)
		&& SkeetoFeaturesOn() && g_run.load(std::memory_order_relaxed)
		&& g_paintInGame.load(std::memory_order_relaxed);
	// Mounted guns consume attack while m_hActiveWeapon can still be a pistol.
	// Read the player state before synthetic input, outside the weapon cache.
	const bool needsMountState = holding || g_holdSemiMacroUp || reloadActive;
	const auto mount = needsMountState ? HoldSemiReadMountState() : HoldSemiMountState::OnFoot;
	if (mount != HoldSemiMountState::OnFoot) {
		HoldSemiAutoReloadTick(false, now);
		HoldSemiYieldAttackToMount(mount == HoldSemiMountState::Mounted && holding);
		HoldSemiUpdateStatus(active, holding, widx);
		return;
	}
	// Weapon identity gates both the pulse and the shotgun reload.
	if (active || reloadActive) HoldSemiRefreshIdentity();
	HoldSemiAutoReloadTick(reloadActive, now);
	const bool aacSession = g_optClientHoldSemiAac && holding
		&& !g_holdSemiUiGate && g_holdSemiWeaponState == 1;
	if (aacSession && !g_holdSemiAacSession && !g_holdSemiMacroUp) {
		// Do not truncate the first physical press, or a press after UI/weapon/session changes.
		g_holdSemiMacroDownAt = now;
		g_holdSemiNextCycle = HoldSemiNextCycleMs();
	}
	g_holdSemiAacSession = aacSession;
	// Every stop path must release: a synthetic press left held would stick.
	// Our own synthetic release must never be mistaken for the player letting go — that mistake is
	// what broke the first macro build. Only a release Windows reports while we are NOT holding the
	// button down (checked below) counts as the player's.
	const bool sessionOn = holding || g_holdSemiMacroUp;
	if (!active || !sessionOn || g_holdSemiUiGate
		|| (g_optClientHoldSemiAac && !holding)) {
		HoldSemiMacroAbort();
		HoldSemiUpdateStatus(active, sessionOn, widx);
		return;
	}
	// Weapon gate, deliberately restored: without it every long press becomes rapid clicking, and hold
	// actions such as using a medkit get cut off the moment they start. Only guns that fire once per
	// press qualify, resolved by the HUD's field-proven classifier so the list lives in one place.
	if (g_holdSemiWeaponState != 1) {
		HoldSemiMacroAbort();
		HoldSemiUpdateStatus(active, sessionOn, widx);
		return;
	}
	HoldSemiUpdateStatus(active, sessionOn, widx);
	// Pulse. The release has to be ours and the press has to end the cycle: a cycle that ends
	// with a synthetic release makes the engine believe the player let go, which is exactly why the
	// earlier build clicked once and then went silent. So the button is left DOWN at every cycle end.
	if (g_holdSemiMacroUp) {
		if ((LONG)(now - g_holdSemiMacroUpAt) >= (LONG)HoldSemiReleaseMs()
			&& (!g_optClientHoldSemiAac
				|| (LONG)(now - g_holdSemiLastPressAt) >= (LONG)(HoldSemiCycleBaseMs() + kHoldSemiAacUpMs))) {
			if (g_optClientHoldSemiAac && !HoldSemiCanInject()) {
				HoldSemiMacroAbort();
				g_holdSemiAacSession = false;
				return;
			}
			g_holdSemiMacroUp = false;
			g_holdSemiMacroDownAt = now;
			g_holdSemiLastPressAt = now;
			g_holdSemiNextCycle = HoldSemiNextCycleMs();
			++g_holdSemiClicks;
			if (!HoldSemiInjectMouse(true)) ++g_holdSemiClickFails;
		}
		return;
	}
	// The physical state is the session's clock: the hook reports the player's own events even while a
	// synthetic press is in effect, which is what makes a stuck autofire impossible.
	if (!g_holdSemiPhysDown.load(std::memory_order_relaxed)) {
		HoldSemiMacroAbort();
		HoldSemiUpdateStatus(active, false, widx);
		return;
	}
	if ((LONG)(now - g_holdSemiMacroDownAt) < (LONG)g_holdSemiNextCycle) return;
	// Hard floor on the press rate: an abort/re-arm cycle must never push the edge count up.
	if ((LONG)(now - g_holdSemiLastPressAt) < (LONG)HoldSemiCycleBaseMs()) return;
	if (!HoldSemiCanInject()) return;
	if (HoldSemiInjectMouse(false)) {
		g_holdSemiMacroUp = true;
		g_holdSemiMacroUpAt = now;
	} else {
		// A refused release does not arm a press. Retry at the normal cadence,
		// not on every Paint while the button is still held.
		g_holdSemiMacroDownAt = now;
		++g_holdSemiClickFails;
	}
}


const wchar_t* HoldSemiStatusText() {
	return g_holdSemiStatus;
}

DWORD HoldSemiCycleSpanMs() {
	const int r = g_holdSemiRate < 0 ? 0 : (g_holdSemiRate >= kHoldSemiRateCount ? kHoldSemiRateCount - 1 : g_holdSemiRate);
	return kHoldSemiRateSpan[r];
}

unsigned HoldSemiClickCount() { return g_holdSemiClicks; }
unsigned HoldSemiClickFailCount() { return g_holdSemiClickFails; }

static void HoldSemiSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_hold_semiauto_fire=%d\n", g_optClientHoldSemiFire ? 1 : 0);
	fprintf(f, "client_hold_semiauto_aac=%d\n", g_optClientHoldSemiAac ? 1 : 0);
	fprintf(f, "client_hold_semiauto_rate=%d\n", g_holdSemiRate);
	fprintf(f, "shotgun_autoreload_pump=%d\n", g_optShotgunReloadPump ? 1 : 0);
	fprintf(f, "shotgun_autoreload_auto=%d\n", g_optShotgunReloadAuto ? 1 : 0);
}
static void HoldSemiSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "client_hold_semiauto_fire") && sscanf(value, "%d", &v) == 1)
		g_optClientHoldSemiFire = v != 0;
	else if (!_stricmp(key, "client_hold_semiauto_aac") && sscanf(value, "%d", &v) == 1)
		g_optClientHoldSemiAac = v != 0;
	else if (!_stricmp(key, "client_hold_semiauto_rate") && sscanf(value, "%d", &v) == 1) {
		g_holdSemiRate = (v < 0) ? 0 : ((v >= kHoldSemiRateCount) ? kHoldSemiRateCount - 1 : v);
	} else if (!_stricmp(key, "shotgun_autoreload_pump") && sscanf(value, "%d", &v) == 1)
		g_optShotgunReloadPump = v != 0;
	else if (!_stricmp(key, "shotgun_autoreload_auto") && sscanf(value, "%d", &v) == 1)
		g_optShotgunReloadAuto = v != 0;
}
struct HoldSemiSettingsReg {
	HoldSemiSettingsReg() {
		SkeetoSettingsRegister({ "hold_to_fire", &HoldSemiSettingsSave, &HoldSemiSettingsLoad, &HoldSemiSettingsResetDefaults });
	}
};

bool HoldSemiMenuKey(int digit) {
	if (g_menuPage != kMenuPageHoldSemiSetup) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageSkeetoScript;
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (digit < 1 || digit > HoldSemiMenuCount()) return false;
	const HoldSemiMenuItem& item = kHoldSemiMenuItems[digit - 1];
	switch (item.action) {
	case HoldSemiMenuAction::Toggle:
		g_optClientHoldSemiFire = !g_optClientHoldSemiFire;
		break;
	case HoldSemiMenuAction::CycleRate:
		g_holdSemiRate = (g_holdSemiRate + 1) % kHoldSemiRateCount;
		break;
	case HoldSemiMenuAction::ToggleAac:
		g_optClientHoldSemiAac = !g_optClientHoldSemiAac;
		break;
	default:
		return false;
	}
	SaveSettings();
	MenuMarkDirty();
	Log("menu: holdSemi setup on=%d aac=%d rate=%d base=%u",
		g_optClientHoldSemiFire ? 1 : 0, g_optClientHoldSemiAac ? 1 : 0, g_holdSemiRate,
		(unsigned)HoldSemiCycleBaseMs());
	EngClientCmd("play buttons/button14");
	return true;
}
static HoldSemiSettingsReg g_holdSemiSettingsReg;
