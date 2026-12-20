#include "clientux/listen/skeeto_listen_local.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include "settings/skeeto_listen_local_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_fcvar_bits.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_proxy_bridge.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>

static std::atomic_bool g_localMeleeMapEdge{false};
static std::atomic_bool g_localMeleeHookActive{false};
static bool g_localMeleeWanted = false;
static int g_localMeleeTries = 0;
static DWORD g_localMeleeNext = 0;
static HMODULE g_localMeleeServerMod = nullptr;
static uint8_t* g_localMeleeSwingFn = nullptr;
static uint8_t* g_localMeleeSwingTramp = nullptr;
static uint8_t g_localMeleeSwingOrig[8]{};
static constexpr int kLocalMeleeSwingPatchBytes = 7; // 55 8B EC 53 56 8B F1
// Retail x86: the StartMeleeSwing resolver verifies the NextPrimary write.
static constexpr int kServerMeleeNextPrimary = 0x13F0;
// CBaseAnimating::m_flModelScale on server; SendProp imm next to playback rate 0x454.
static constexpr int kServerModelScale = 0x450;
static constexpr int kServerViewOffset = 0x80; // m_vecViewOffset[0] SendProp imm
static std::atomic_bool g_localNoFallMapEdge{false};
static std::atomic_bool g_localNoFallHookActive{false};
static bool g_localNoFallWanted = false;
static int g_localNoFallTries = 0;
static DWORD g_localNoFallNext = 0;
// Same path as SourceMod SDKHooks OnTakeDamage. SM gamedata windows=72; this
// server.dll TakeDamage calls [vtable+0x120]. Spawn=24 already matches SM.
static constexpr int kServerOnTakeDamageVmt = 72;
static constexpr int kTakeDamageTypeOff = 0x48; // CTakeDamageInfo::m_bitsDamageType (L4D2)
static constexpr int kDmgFall = 32;
using ServerOnTakeDamageFn = int(__fastcall*)(void* self, void* edx, void* info);
static ServerOnTakeDamageFn g_origServerOnTakeDamage = nullptr;
static void** g_localNoFallVt = nullptr;
// Hard gate: THIS process is running the game server (ServerGameDLL LevelInit /
// GameFrame, or gpGlobals tickcount advancing). Loopback is a fallback for solo
// `map`. Do not use "any dotted IP / ping>12ms" — lobby local (Steam relay / LAN)
// looks like a remote server but is still our listen host.
// server.dll leftover on a remote client is not enough. Official / someone else's
// server: never write, restore anything we already wrote.
// =============================================================================
static CRITICAL_SECTION g_listenCs;
static bool g_listenCsInit = false;
std::atomic_bool g_listenHost{false};
static std::atomic_bool g_listenMapHost{false};
static std::atomic_bool g_listenServerSimLive{false};
static std::atomic<int> g_listenSimPrevTick{-1};
static std::atomic<DWORD> g_listenSimPrevAt{0};
static bool g_listenMutated = false;
static bool g_listenDirty = false;
static constexpr int kEngineNetChanInfoSlot = 74;
static float* g_hostTickInterval = nullptr;
static float g_hostTickSaved = 0.f;
static bool g_hostTickSavedOk = false;
static int g_listenAppliedTick = 30;
static int g_aaCmdApplied = -1;
// Last EngineVGui::Paint interval (ms). Used to skip heavy Trace work after hitch.
std::atomic<DWORD> g_paintLastDtMs{ 0 };
std::atomic<DWORD> g_spawnQuietUntil{ 0 };

struct ListenCvarSnap {
	const char* name;
	bool saved;
	bool wrote;
	bool hasMaxOk;
	int flags;
	int n;
	float f;
	unsigned char hasMax;
};
static ListenCvarSnap g_listenSnaps[] = {
	{ "sv_minrate", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_maxrate", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_mincmdrate", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_maxcmdrate", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_minupdaterate", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_maxupdaterate", false, false, false, 0, 0, 0.f, 0 },
	{ "net_splitpacket_maxrate", false, false, false, 0, 0, 0.f, 0 },
	{ "net_splitrate", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_client_min_interp_ratio", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_client_max_interp_ratio", false, false, false, 0, 0, 0.f, 0 },
	{ "nb_update_frequency", false, false, false, 0, 0, 0.f, 0 },
	{ "nb_update_framelimit", false, false, false, 0, 0, 0.f, 0 },
	{ "cl_interp", false, false, false, 0, 0, 0.f, 0 },
	{ "cl_interp_ratio", false, false, false, 0, 0, 0.f, 0 },
	{ "cl_updaterate", false, false, false, 0, 0, 0.f, 0 },
	{ "cl_cmdrate", false, false, false, 0, 0, 0.f, 0 },
	{ "rate", false, false, false, 0, 0, 0.f, 0 },
	{ "fps_max", false, false, false, 0, 0, 0.f, 0 },
	// Solo idle: without these the game refuses / immediately cancels when you are the only human.
	{ "sb_all_bot_game", false, false, false, 0, 0, 0.f, 0 },
	{ "allow_all_bot_survivor_team", false, false, false, 0, 0, 0.f, 0 },
	{ "precache_all_survivors", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_airaccelerate", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_airaccelerate_raycast", false, false, false, 0, 0, 0.f, 0 },
	{ "sv_pausable", false, false, false, 0, 0, 0.f, 0 },
};
static constexpr int kListenSnapCount = (int)(sizeof(g_listenSnaps) / sizeof(g_listenSnaps[0]));

static void ListenCsEnsure() {
	if (g_listenCsInit) return;
	InitializeCriticalSection(&g_listenCs);
	g_listenCsInit = true;
}

bool ListenAddrIsStrictLoopback(const char* a) {
	if (!a || !a[0]) return false;
	if (_strnicmp(a, "loopback", 8) == 0) {
		const char c = a[8];
		return c == 0 || c == ':' || c == ' ' || c == '\t';
	}
	if (_strnicmp(a, "localhost", 9) == 0) {
		const char c = a[9];
		return c == 0 || c == ':' || c == ' ' || c == '\t';
	}
	return false;
}

bool ListenAddrIsLoopback(const char* a) {
	if (!a || !a[0]) return false;
	if (ListenAddrIsStrictLoopback(a))
		return true;
	if (!strncmp(a, "127.", 4))
		return true;
	if (_strnicmp(a, "::1", 3) == 0)
		return true;
	return false;
}

static bool ListenAddrLooksRemote(const char* a) {
	if (!a || !a[0]) return false;
	if (ListenAddrIsLoopback(a)) return false;
	if (!strncmp(a, "0.0.0.0", 7)) return false;
	bool dot = false, digit = false;
	for (const char* p = a; *p && *p != ':'; ++p) {
		if (*p == '.') dot = true;
		if (*p >= '0' && *p <= '9') digit = true;
	}
	return dot && digit;
}

bool ListenPtrLooksObject(void* inst) {
	if (!PtrCommitted(inst)) return false;
	void** vt = *(void***)inst;
	return PtrCommitted(vt);
}

const char* ListenChanAddr(void* nc) {
	if (!nc || !ListenPtrLooksObject(nc)) return "";
	using AddrFn = const char*(__thiscall*)(void*);
	static const int kAddrSlot[] = { 1, 2, 0 };
	for (int i = 0; i < 3; ++i) {
		auto fn = (AddrFn)VGet(nc, kAddrSlot[i]);
		if (!fn || !IsExec((void*)fn)) continue;
		const char* a = fn(nc);
		// Demo playback / teardown can return a non-null junk pointer (observed 0x1c).
		// PtrCommitted before any dereference — !a[0] first AV'd on playdemo.
		if (!a || !PtrCommitted(a) || !a[0]) continue;
		if (ListenAddrIsLoopback(a) || ListenAddrLooksRemote(a) || strchr(a, ':'))
			return a;
	}
	return "";
}

static bool ListenChanCallIsLoopback(void* nc) {
	if (!nc || !ListenPtrLooksObject(nc)) return false;
	using Fn = bool(__thiscall*)(void*);
	auto fn = (Fn)VGet(nc, 6);
	if (!fn || !IsExec((void*)fn)) return false;
	return fn(nc);
}

static float ListenChanLatency(void* nc) {
	if (!nc || !ListenPtrLooksObject(nc)) return -1.f;
	using Fn = float(__thiscall*)(void*, int);
	static const int kSlot[] = { 10, 9, 11 };
	for (int i = 0; i < 3; ++i) {
		auto fn = (Fn)VGet(nc, kSlot[i]);
		if (!fn || !IsExec((void*)fn)) continue;
		const float v = fn(nc, 0);
		if (v >= 0.f && v < 2.f)
			return v;
	}
	return -1.f;
}

static bool ListenChanIsLoopback(void* nc) {
	if (!nc) return false;
	if (ListenAddrIsStrictLoopback(ListenChanAddr(nc)))
		return true;
	return ListenChanCallIsLoopback(nc) && !ListenAddrLooksRemote(ListenChanAddr(nc));
}

static bool ListenServerDllLoaded() {
	if (GetModuleHandleA("server.dll"))
		return true;
	if (!g_gameL4d2Dir[0])
		return false;
	char path[MAX_PATH]{};
	snprintf(path, sizeof(path), "%s\\bin\\server.dll", g_gameL4d2Dir);
	HMODULE h = nullptr;
	if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, path, &h) && h)
		return true;
	return false;
}

void* EngNetChanFromClient() {
	if (!g_engine || !IfaceAlive(g_engine) || !EngConnected()) return nullptr;
	// Verified VEngineClient013 slot 74 returns the client's channel. Demos can
	// legitimately have none; adjacent slots have unrelated, incompatible ABIs.
	using Fn = void*(__thiscall*)(void*);
	auto fn = (Fn)VGet(g_engine, kEngineNetChanInfoSlot);
	if (!fn || !IsExec((void*)fn)) return nullptr;
	void* nc = fn(g_engine);
	return nc && ListenPtrLooksObject(nc) ? nc : nullptr;
}

static void* EngNetChan() {
	return EngNetChanFromClient();
}

static void ListenNoteServerSim();

bool ListenDetectHost() {
	if (!g_run.load(std::memory_order_relaxed))
		return false;
	if (!g_engine || !IfaceAlive(g_engine) || !EngConnected())
		return false;
	ListenNoteServerSim();
	// This process is simulating the listen/dedicated server (lobby local included).
	if (g_listenMapHost.load(std::memory_order_relaxed)
		|| g_listenServerSimLive.load(std::memory_order_relaxed))
		return true;
	// Solo `map` / loopback before gpGlobals has ticked.
	void* nc = EngNetChan();
	if (!nc)
		return false;
	const char* addr = ListenChanAddr(nc);
	if (ListenAddrIsLoopback(addr))
		return true;
	if (ListenChanCallIsLoopback(nc) && !ListenAddrLooksRemote(addr))
		return true;
	return false;
}

static void ListenLogDetect(const char* why) {
	static DWORD s_last = 0;
	const DWORD now = GetTickCount();
	if (now - s_last < 2000 && why && why[0] != '!')
		return;
	s_last = now;
	void* nc = EngNetChan();
	const char* addr = ListenChanAddr(nc);
	Log("listen: %s host=%d server=%d mapHost=%d sim=%d connected=%d ingame=%d nc=%p addr='%s' loop=%d lat=%.3f idx=%d",
		why ? why : "?",
		ListenDetectHost() ? 1 : 0,
		ListenServerDllLoaded() ? 1 : 0,
		g_listenMapHost.load(std::memory_order_relaxed) ? 1 : 0,
		g_listenServerSimLive.load(std::memory_order_relaxed) ? 1 : 0,
		EngConnected() ? 1 : 0,
		EngInGame() ? 1 : 0,
		nc,
		addr && addr[0] ? addr : "-",
		ListenChanIsLoopback(nc) ? 1 : 0,
		ListenChanLatency(nc),
		kEngineNetChanInfoSlot);
}
static ListenCvarSnap* ListenSnapFind(const char* name) {
	for (int i = 0; i < kListenSnapCount; ++i) {
		if (_stricmp(g_listenSnaps[i].name, name) == 0)
			return &g_listenSnaps[i];
	}
	return nullptr;
}

static void ListenSnapCapture(ListenCvarSnap* s) {
	if (!s || s->saved) return;
	void* var = CvarFind(s->name);
	if (!var) return;
	s->flags = CvarFlagsOf(var);
	if (!CvarReadPair(var, &s->n, &s->f))
		return;
	void* parent = CvarParent(var);
	if (parent && PtrCommitted((uint8_t*)parent + 0x3C)) {
		unsigned char b = *((uint8_t*)parent + 0x3C);
		if (b <= 1) {
			s->hasMax = b;
			s->hasMaxOk = true;
		}
	}
	s->saved = true;
}

bool ListenLocalCvarWriteInt(const char* name, int v) {
	ListenCvarSnap* s = ListenSnapFind(name);
	if (s) ListenSnapCapture(s);
	void* var = CvarFind(name);
	if (!var) return false;
	if (s && s->hasMaxOk) {
		void* parent = CvarParent(var);
		if (parent && PtrCommitted((uint8_t*)parent + 0x3C))
			*((uint8_t*)parent + 0x3C) = 0;
	}
	char buf[48]{};
	snprintf(buf, sizeof(buf), "%d", v);
	const bool ok = CvarWriteValue(name, buf);
	if (s) s->wrote = true;
	g_listenMutated = true;
	return ok;
}

static bool ListenPokeFloat(float* slot, float want) {
	if (!slot || !PtrCommitted(slot)) return false;
	DWORD old = 0;
	if (VirtualProtect(slot, 4, PAGE_READWRITE, &old)) {
		*slot = want;
		DWORD tmp = 0;
		VirtualProtect(slot, 4, old, &tmp);
	} else {
		skmem::NoteFault((uintptr_t)_ReturnAddress());
		return false;
	}
	return true;
}
static bool ListenCvarWriteFloat(const char* name, float v) {
	ListenCvarSnap* s = ListenSnapFind(name);
	if (s) ListenSnapCapture(s);
	void* var = CvarFind(name);
	if (!var) return false;
	if (s && s->hasMaxOk) {
		void* parent = CvarParent(var);
		if (parent && PtrCommitted((uint8_t*)parent + 0x3C))
			*((uint8_t*)parent + 0x3C) = 0;
	}
	char buf[48]{};
	snprintf(buf, sizeof(buf), "%g", (double)v);
	const bool ok = CvarWriteValue(name, buf);
	if (s) s->wrote = true;
	g_listenMutated = true;
	void* parent = CvarParent(var);
	if (parent && PtrCommitted(parent)) {
		uint8_t* p = (uint8_t*)parent;
		Log("listen: cvar %s write=%.4f fValue=+2C=%.4f n=+30=%d ok=%d",
			name, v, *(float*)(p + 0x2C), *(int*)(p + 0x30), ok ? 1 : 0);
	}
	return ok;
}

static float* ListenResolveHostTick() {
	if (g_hostTickInterval && PtrCommitted(g_hostTickInterval)) {
		const float v = *g_hostTickInterval;
		if (v >= 0.007f && v <= 0.05f)
			return g_hostTickInterval;
		g_hostTickInterval = nullptr;
	}
	void* es = GetIface("engine.dll", "VEngineServer021");
	if (!es) es = GetIface("engine.dll", "VEngineServer022");
	if (!es || !IfaceAlive(es))
		return nullptr;
	void* fn = VGet(es, 0x50);
	if (!fn || !IsExec(fn))
		return nullptr;
	uint8_t* p = (uint8_t*)fn;
	uintptr_t obj = 0;
	if (p[6] == 0xA1)
		obj = *(uintptr_t*)(p + 7);
	else
		obj = *(uintptr_t*)(p + 7);
	if (!obj || !PtrCommitted((void*)obj))
		return nullptr;
	float* interval = (float*)(obj + 8);
	if (!PtrCommitted(interval))
		return nullptr;
	const float v = *interval;
	if (!(v >= 0.007f && v <= 0.05f))
		return nullptr;
	g_hostTickInterval = interval;
	Log("listen: host interval ptr=%p value=%.6f (tick~%.0f)",
		(void*)interval, v, (v > 0.f) ? (1.f / v) : 0.f);
	return interval;
}

static uint8_t* ListenGlobalsBase() {
	static uint8_t* s_g = nullptr;
	static DWORD s_at = 0;
	const DWORD now = GetTickCount();
	if (s_g && PtrCommitted(s_g + 0x1C) && now - s_at < 250)
		return s_g;
	s_at = now;
	s_g = nullptr;
	void* pim = GetIface("server.dll", "PlayerInfoManager002");
	if (!pim || !IfaceAlive(pim))
		return nullptr;
	using Fn = void*(__thiscall*)(void*);
	auto fn = (Fn)VGet(pim, 1);
	if (!fn || !IsExec((void*)fn))
		return nullptr;
	uint8_t* g = (uint8_t*)fn(pim);
	if (!g || !PtrCommitted(g + 0x1C))
		return nullptr;
	s_g = g;
	return s_g;
}

// CGlobalVarsBase: tickcount at +24, interval_per_tick at +0x1C.
// Advancing tickcount means THIS process is running the server sim (listen host).
static void ListenNoteServerSim() {
	if (!EngConnected()) {
		g_listenServerSimLive.store(false, std::memory_order_relaxed);
		g_listenSimPrevTick.store(-1, std::memory_order_relaxed);
		return;
	}
	uint8_t* g = ListenGlobalsBase();
	if (!g || !PtrCommitted(g + 24)) {
		g_listenServerSimLive.store(false, std::memory_order_relaxed);
		return;
	}
	const int tick = *(int*)(g + 24);
	const int prev = g_listenSimPrevTick.load(std::memory_order_relaxed);
	const DWORD now = GetTickCount();
	if (prev >= 0 && tick != prev)
		g_listenServerSimLive.store(true, std::memory_order_relaxed);
	else {
		const DWORD at = g_listenSimPrevAt.load(std::memory_order_relaxed);
		if (now - at > 1500)
			g_listenServerSimLive.store(false, std::memory_order_relaxed);
	}
	if (tick != prev) {
		g_listenSimPrevTick.store(tick, std::memory_order_relaxed);
		g_listenSimPrevAt.store(now, std::memory_order_relaxed);
	}
}

static float* ListenResolveGlobalsInterval() {
	void* pim = GetIface("server.dll", "PlayerInfoManager002");
	if (!pim || !IfaceAlive(pim))
		return nullptr;
	using Fn = void*(__thiscall*)(void*);
	auto fn = (Fn)VGet(pim, 1);
	if (!fn || !IsExec((void*)fn))
		return nullptr;
	uint8_t* g = (uint8_t*)fn(pim);
	if (!g || !PtrCommitted(g + 0x1C))
		return nullptr;
	float* slot = (float*)(g + 0x1C);
	const float v = *slot;
	if (v != 0.f && !(v >= 0.007f && v <= 0.05f))
		return nullptr;
	return slot;
}

static bool ListenWriteHostTick(int tick, bool alsoGlobals) {
	if (tick < 30) tick = 30;
	if (tick > 128) tick = 128;
	float* slot = ListenResolveHostTick();
	if (!slot) return false;
	const float want = 1.f / (float)tick;
	const float cur = *slot;
	const float d = (cur > want) ? (cur - want) : (want - cur);
	const bool same = (d <= 0.00005f);
	if (!same) {
		if (!g_hostTickSavedOk) {
			g_hostTickSaved = cur;
			g_hostTickSavedOk = true;
		}
		ListenPokeFloat(slot, want);
	}
	if (alsoGlobals) {
		float* gi = ListenResolveGlobalsInterval();
		if (gi) {
			const float gv = *gi;
			const float gd = (gv > want) ? (gv - want) : (want - gv);
			if (gd > 0.00005f) {
				ListenPokeFloat(gi, want);
				Log("listen: gpGlobals interval -> %.6f", want);
			}
		}
	}
	g_listenMutated = true;
	g_listenAppliedTick = tick;
	if (!same)
		Log("listen: host interval -> %.6f (tick %d) globals=%d", want, tick, alsoGlobals ? 1 : 0);
	return true;
}

static void ListenApplyRates(int tick) {
	if (tick < 30) tick = 30;
	ListenLocalCvarWriteInt("sv_minrate", tick * 1000);
	ListenLocalCvarWriteInt("sv_maxrate", tick * 1000);
	ListenLocalCvarWriteInt("sv_mincmdrate", tick);
	ListenLocalCvarWriteInt("sv_maxcmdrate", tick);
	ListenLocalCvarWriteInt("sv_minupdaterate", tick);
	ListenLocalCvarWriteInt("sv_maxupdaterate", tick);
	ListenLocalCvarWriteInt("net_splitpacket_maxrate", (tick / 2) * 1000);
	ListenLocalCvarWriteInt("net_splitrate", 2);
	ListenLocalCvarWriteInt("cl_updaterate", tick);
	ListenLocalCvarWriteInt("cl_cmdrate", tick);
	ListenLocalCvarWriteInt("rate", tick * 1000);
	int fps = ConVarReadIntBounded(CvarFind("fps_max"), 0, 1000);
	if (fps > 0 && fps < tick)
		ListenLocalCvarWriteInt("fps_max", 0);
}

static bool ListenNbWantedFreq(float* out) {
	if (!out) return false;
	if (g_optLocalNb == 1) {
		*out = 0.066f;
		return true;
	}
	if (g_optLocalNb == 2) {
		*out = 0.024f;
		return true;
	}
	if (g_optLocalNb == 3) {
		*out = 0.1f; // engine default
		return true;
	}
	return false; // 0 = 不改：不写 nb_*，避免和本地插件抢
}

static void ListenApplyNb() {
	float freq = 0.f;
	if (!ListenNbWantedFreq(&freq))
		return;
	ListenCvarWriteFloat("nb_update_frequency", freq);
	// ShouldUpdate: framelimit==0 skips the flagged path (Charger/Hunter never start
	// abilities). 15/30ms is the engine default but on listen+high tick commons burn
	// that budget first, so SI slide forever and never Think. Large positive = flagged
	// bots actually run. Frequency still controls how often they are scheduled.
	ListenCvarWriteFloat("nb_update_framelimit", 100.f);
}

void ListenLocalRestoreNamed(const char* const* names) {
	if (!names) return;
	for (int i = 0; names[i]; ++i) {
		ListenCvarSnap* s = ListenSnapFind(names[i]);
		if (!s || !s->saved || !s->wrote) continue;
		void* var = CvarFind(s->name);
		if (var) {
			CvarPokePair(var, s->n, s->f);
			if (s->hasMaxOk) {
				void* parent = CvarParent(var);
				if (parent && PtrCommitted((uint8_t*)parent + 0x3C))
					*((uint8_t*)parent + 0x3C) = s->hasMax;
			}
			CvarWriteFlags(var, s->flags);
		}
		s->wrote = false;
	}
}

static void ListenApplyAllow0Lerp() {
	ListenLocalCvarWriteInt("sv_client_min_interp_ratio", -1);
	ListenLocalCvarWriteInt("sv_client_max_interp_ratio", 1);
}

static void ListenApplyPausable() {
	if (g_optLocalPausable) {
		ListenLocalCvarWriteInt("sv_pausable", 1);
		return;
	}
	ListenCvarSnap* s = ListenSnapFind("sv_pausable");
	if (s && s->wrote)
		EngClientCmdUnrestricted("unpause");
	static const char* kPause[] = { "sv_pausable", nullptr };
	ListenLocalRestoreNamed(kPause);
}

static void ListenApplyLerp() {
	if (g_optLocalLerp < 0) return;
	ListenCvarWriteFloat("cl_interp", (float)g_optLocalLerp / 1000.f);
	ListenCvarWriteFloat("cl_interp_ratio", 0.f);
}

static void ListenApplyIdleBotAllow() {
	// Same requirement as solo-idle guides / most SM servers: keep running with only bots.
	const bool a = ListenLocalCvarWriteInt("sb_all_bot_game", 1);
	const bool b = ListenLocalCvarWriteInt("allow_all_bot_survivor_team", 1);
	Log("listen: idle bot allow sb_all_bot_game=%d allow_team=%d", a ? 1 : 0, b ? 1 : 0);
}

static void ListenApplyAirAccel() {
	// Never touch this during server LevelInit / loading — a bad IConVar
	// SetValue call crashed server.dll+F28DF on the loading screen.
	// Only the game thread (EngineVGui::Paint). Worker-thread ClientCmd
	// can drop KEY_UP and leave +forward latched.
	if (!g_paintTid || GetCurrentThreadId() != g_paintTid)
		return;
	int want = 10;
	if (g_optLocalAa == 100 || g_optLocalAa == 400 || g_optLocalAa == 1000)
		want = g_optLocalAa;
	if (g_aaCmdApplied == want)
		return;
	ListenCvarSnap* snap = ListenSnapFind("sv_airaccelerate");
	if (want == 10 && (!snap || !snap->wrote)) {
		g_aaCmdApplied = 10;
		return;
	}
	if (g_paintInGame.load(std::memory_order_relaxed)) {
		// cached this Paint — skip extra EngInGame
	} else if (!g_engine || !EngInGame() || EngDrawingLoading()) {
		return;
	}
	if (want == 10) {
		static const char* kAir[] = { "sv_airaccelerate", nullptr };
		ListenLocalRestoreNamed(kAir);
		if (snap) snap->saved = false;
		g_aaCmdApplied = 10;
		return;
	}
	ListenSnapCapture(snap);
	if (!snap || !snap->saved) return;
	CvarSetInt("sv_airaccelerate", want);
	snap->wrote = true;
	g_aaCmdApplied = want;
	if (want != 10)
		g_listenMutated = true;
	Log("listen: sv_airaccelerate %d", want);
}

static void ListenRestoreAirAccel(const char* why) {
	static const char* kAir[] = { "sv_airaccelerate", nullptr };
	ListenLocalRestoreNamed(kAir);
	g_aaCmdApplied = -1;
	(void)why;
}

// Solo AFK (all-bot) often spams chat with director flow errors — mute the string in-process.
static char* g_flowSpamStr = nullptr;
static char g_flowSpamOrig = 0;
static bool g_flowSpamMuted = false;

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

static void ListenMuteDirectorFlowSpam(bool mute) {
	if (mute == g_flowSpamMuted) return;
	if (mute) {
		if (!g_flowSpamStr) {
			g_flowSpamStr = FindModCString("server.dll", "ERROR: FLOW IS BROKEN");
			if (!g_flowSpamStr)
				g_flowSpamStr = FindModCString("server.dll", "FLOW IS BROKEN");
		}
		if (!g_flowSpamStr || !g_flowSpamStr[0]) {
			Log("listen: flow-spam string not found (ok if unused)");
			return;
		}
		DWORD old = 0;
		if (!VirtualProtect(g_flowSpamStr, 1, PAGE_READWRITE, &old)) return;
		g_flowSpamOrig = g_flowSpamStr[0];
		g_flowSpamStr[0] = '\0';
		VirtualProtect(g_flowSpamStr, 1, old, &old);
		g_flowSpamMuted = true;
		Log("listen: muted director flow-spam chat");
	} else {
		if (g_flowSpamStr && g_flowSpamMuted && g_flowSpamOrig) {
			DWORD old = 0;
			if (VirtualProtect(g_flowSpamStr, 1, PAGE_READWRITE, &old)) {
				g_flowSpamStr[0] = g_flowSpamOrig;
				VirtualProtect(g_flowSpamStr, 1, old, &old);
			}
		}
		g_flowSpamMuted = false;
		g_flowSpamOrig = 0;
		Log("listen: restored director flow-spam string");
	}
}

// go_afk_unlock + direct GoAwayFromKeyboard (left4dhooks-style).
// Vanilla command only sets a timer; PreThink later calls GoAway — flaky alone.
// JMP Input_GoAwayFromKeyboard -> call GoAwayFromKeyboard(this) so bind works every time.
enum {
	kAfkPreComp = 0, // PreThink +309: jcc -> 6xNOP (versus)
	kAfkPreHuman,    // PreThink +428: cmp imm 1->0 (auto-idle when alone)
	kAfkPreHumanJle, // PreThink +429: jle -> NOP
	kAfkSlotCount
};
struct AfkSlot {
	uint8_t* p;
	uint8_t orig[8];
	uint8_t patch[8];
	int n;
	bool applied;
	bool mismatch;
};
static AfkSlot g_afkSlot[kAfkSlotCount]{};
static HMODULE g_afkServerMod = nullptr;
static bool g_afkResolved = false;
static bool g_afkResolveFail = false;
static bool g_afkLoggedFail = false;
static uint8_t* g_afkInputFn = nullptr;
static uint8_t* g_afkGoAwayFn = nullptr;
static uint8_t* g_afkStub = nullptr;
static uint8_t g_afkInputOrig[5]{};
static bool g_afkInputDetoured = false;

bool AfkWrite(uint8_t* p, const uint8_t* src, int n) {
	if (!p || n <= 0 || n > 8 || !PtrCommitted(p)) return false;
	DWORD old = 0, tmp = 0;
	if (!VirtualProtect(p, (SIZE_T)n, PAGE_EXECUTE_READWRITE, &old))
		return false;
	memcpy(p, src, (size_t)n);
	VirtualProtect(p, (SIZE_T)n, old, &tmp);
	FlushInstructionCache(GetCurrentProcess(), p, (SIZE_T)n);
	return true;
}

static bool AfkMemEq(const uint8_t* p, const uint8_t* b, int n) {
	return p && b && n > 0 && memcmp(p, b, (size_t)n) == 0;
}

static void AfkRemoveInputDetour() {
	if (!g_afkInputDetoured) return;
	if (g_afkInputFn && PtrCommitted(g_afkInputFn)
		&& GetModuleHandleA("server.dll") == g_afkServerMod)
		AfkWrite(g_afkInputFn, g_afkInputOrig, 5);
	g_afkInputDetoured = false;
	Log("listen: afk Input detour removed");
}

static void AfkForgetSlots() {
	AfkRemoveInputDetour();
	for (int i = 0; i < kAfkSlotCount; ++i) {
		AfkSlot& s = g_afkSlot[i];
		s.p = nullptr;
		s.n = 0;
		s.applied = false;
		s.mismatch = false;
		memset(s.orig, 0, sizeof(s.orig));
		memset(s.patch, 0, sizeof(s.patch));
	}
	g_afkResolved = false;
	g_afkInputFn = nullptr;
	g_afkGoAwayFn = nullptr;
}

static bool AfkFillSlot(AfkSlot& s, uint8_t* p, const uint8_t* patch, int n, const uint8_t* expect, int expectN) {
	s.p = nullptr;
	s.n = 0;
	s.mismatch = false;
	if (!p || !PtrCommitted(p) || n <= 0 || n > 8) return false;
	if (expect && expectN > 0 && !AfkMemEq(p, expect, expectN)) {
		s.mismatch = true;
		return false;
	}
	s.p = p;
	s.n = n;
	memcpy(s.patch, patch, (size_t)n);
	memcpy(s.orig, p, (size_t)n);
	return true;
}

static bool AfkEnsureStub() {
	if (g_afkStub) return true;
	g_afkStub = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	if (!g_afkStub) {
		Log("listen: afk stub VirtualAlloc failed");
		return false;
	}
	return true;
}

static bool AfkInstallInputDetour() {
	if (!g_afkInputFn || !g_afkGoAwayFn || !AfkEnsureStub())
		return false;
	int32_t callRel = (int32_t)(g_afkGoAwayFn - (g_afkStub + 5));
	g_afkStub[0] = 0xE8;
	memcpy(g_afkStub + 1, &callRel, 4);
	g_afkStub[5] = 0xC3;
	FlushInstructionCache(GetCurrentProcess(), g_afkStub, 6);

	uint8_t jmp[5] = { 0xE9, 0, 0, 0, 0 };
	int32_t jmpRel = (int32_t)(g_afkStub - (g_afkInputFn + 5));
	memcpy(jmp + 1, &jmpRel, 4);
	if (g_afkInputDetoured) {
		if (!AfkMemEq(g_afkInputFn, jmp, 5))
			AfkWrite(g_afkInputFn, jmp, 5);
		return true;
	}
	memcpy(g_afkInputOrig, g_afkInputFn, 5);
	if (g_afkInputFn[0] != 0x57 || g_afkInputFn[1] != 0x8B || g_afkInputFn[3] != 0xE8) {
		Log("listen: afk Input head %02X %02X %02X %02X (want 57 8B ?? E8) — skip detour input=%p",
			g_afkInputFn[0], g_afkInputFn[1], g_afkInputFn[2], g_afkInputFn[3],
			(void*)g_afkInputFn);
		return false;
	}
	if (!AfkWrite(g_afkInputFn, jmp, 5))
		return false;
	g_afkInputDetoured = true;
	g_listenMutated = true;
	Log("listen: afk Input -> GoAway detour ok input=%p goaway=%p stub=%p",
		(void*)g_afkInputFn, (void*)g_afkGoAwayFn, (void*)g_afkStub);
	return true;
}

static bool ListenAfkResolve() {
	HMODULE mod = GetModuleHandleA("server.dll");
	if (!mod) {
		AfkForgetSlots();
		g_afkServerMod = nullptr;
		g_afkResolveFail = false;
		return false;
	}
	if (mod == g_afkServerMod && g_afkResolved)
		return true;
	if (mod == g_afkServerMod && g_afkResolveFail)
		return false;

	AfkForgetSlots();
	g_afkServerMod = mod;
	g_afkResolveFail = false;

	uintptr_t preHits[8]{};
	const int preN = CountPat("server.dll",
		"55 8B ? 83 ? ? A1 ? ? ? ? 33 ? 89 ? ? 56 57 8B ? E8 ? ? ? ? 8B ? E8",
		preHits, 8);
	const char* inpPat = "57 8B ? E8 ? ? ? ? 84 ? 75 ? 56 6A";
	uintptr_t inpHits[8]{};
	const int inpN = CountPat("server.dll", inpPat, inpHits, 8);
	uintptr_t goHits[8]{};
	const int goN = CountPat("server.dll",
		"55 8B EC 83 EC 08 53 56 57 8B F1 8B 06 8B 90 C8 08 00 00",
		goHits, 8);
	const uintptr_t pre = (preN == 1) ? preHits[0] : 0;
	const uintptr_t inp = (inpN == 1) ? inpHits[0] : 0;
	const uintptr_t go = (goN == 1) ? goHits[0] : 0;
	if (inpN != 1) {
		Log("listen: afk Input sig hits=%d (need 1) — skip Input detour", inpN);
		for (int i = 0; i < inpN && i < 8; ++i)
			Log("  input hit[%d]=%p", i, (void*)inpHits[i]);
	}
	if (preN != 1) {
		Log("listen: afk PreThink sig hits=%d (need 1)", preN);
		for (int i = 0; i < preN && i < 8; ++i)
			Log("  pre hit[%d]=%p", i, (void*)preHits[i]);
	}
	if (goN != 1) {
		Log("listen: afk GoAway sig hits=%d (need 1)", goN);
		for (int i = 0; i < goN && i < 8; ++i)
			Log("  go hit[%d]=%p", i, (void*)goHits[i]);
	}
	if (!pre || !go) {
		g_afkResolveFail = true;
		if (!g_afkLoggedFail) {
			g_afkLoggedFail = true;
			Log("listen: afk sig miss pre=%p input=%p goaway=%p (preN=%d goN=%d)",
				(void*)pre, (void*)inp, (void*)go, preN, goN);
		}
		return false;
	}

	uint8_t* preP = (uint8_t*)pre;
	g_afkInputFn = inp ? (uint8_t*)inp : nullptr;
	g_afkGoAwayFn = (uint8_t*)go;
	const uint8_t nop6[6] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
	const uint8_t nop2[2] = { 0x90, 0x90 };
	const uint8_t expectJcc[1] = { 0x0F };
	const uint8_t human0[1] = { 0x00 };
	const uint8_t expect1[1] = { 0x01 };
	const uint8_t expectJle[1] = { 0x7E };

	bool ok = true;
	ok = AfkFillSlot(g_afkSlot[kAfkPreComp], preP + 309, nop6, 6, expectJcc, 1) && ok;
	ok = AfkFillSlot(g_afkSlot[kAfkPreHuman], preP + 428, human0, 1, expect1, 1) && ok;
	ok = AfkFillSlot(g_afkSlot[kAfkPreHumanJle], preP + 429, nop2, 2, expectJle, 1) && ok;

	if (!ok) {
		g_afkResolveFail = true;
		if (!g_afkLoggedFail) {
			g_afkLoggedFail = true;
			Log("listen: afk PreThink offset mismatch pre+309=%02X pre+428=%02X pre+429=%02X",
				preP[309], preP[428], preP[429]);
		}
		AfkForgetSlots();
		return false;
	}

	g_afkResolved = true;
	Log("listen: afk resolved PreThink=%p Input=%p GoAway=%p", (void*)pre, (void*)inp, (void*)go);
	return true;
}

static bool AfkSlotWanted(int id) {
	return g_optLocalIdleSolo
		&& (id == kAfkPreComp || id == kAfkPreHuman || id == kAfkPreHumanJle);
}

static void ListenAfkRestoreUnlocked(const char* why) {
	AfkRemoveInputDetour();
	bool any = false;
	for (int i = 0; i < kAfkSlotCount; ++i) {
		AfkSlot& s = g_afkSlot[i];
		if (!s.applied) continue;
		if (s.p && PtrCommitted(s.p) && GetModuleHandleA("server.dll") == g_afkServerMod)
			AfkWrite(s.p, s.orig, s.n);
		s.applied = false;
		any = true;
	}
	if (any)
		Log("listen: afk restored (%s)", why ? why : "?");
}

static void ListenAfkRestore(const char* why) {
	ListenCsEnsure();
	EnterCriticalSection(&g_listenCs);
	ListenAfkRestoreUnlocked(why);
	LeaveCriticalSection(&g_listenCs);
}

static void ListenAfkSyncUnlocked() {
	const bool wantAny = g_optLocalIdleSolo || g_optLocalIdleNoDelay;
	if (!wantAny) {
		ListenAfkRestoreUnlocked("opts-off");
		return;
	}
	if (!ListenAfkResolve())
		return;

	int wrote = 0, restored = 0;
	for (int i = 0; i < kAfkSlotCount; ++i) {
		AfkSlot& s = g_afkSlot[i];
		const bool want = AfkSlotWanted(i);
		if (want) {
			if (s.applied && s.p && AfkMemEq(s.p, s.patch, s.n))
				continue;
			if (!s.p || !AfkWrite(s.p, s.patch, s.n)) continue;
			s.applied = true;
			g_listenMutated = true;
			++wrote;
		} else if (s.applied) {
			if (s.p && PtrCommitted(s.p))
				AfkWrite(s.p, s.orig, s.n);
			s.applied = false;
			++restored;
		}
	}

	bool detourOk = true;
	if (g_optLocalIdleNoDelay)
		detourOk = AfkInstallInputDetour();
	else
		AfkRemoveInputDetour();
	Log("listen: afk sync solo=%d nodelay=%d wrote=%d restored=%d detour=%d input0=%02X",
		g_optLocalIdleSolo ? 1 : 0, g_optLocalIdleNoDelay ? 1 : 0, wrote, restored, detourOk ? 1 : 0,
		g_afkInputFn ? g_afkInputFn[0] : 0xFF);
}

static void ListenAfkSync() {
	ListenCsEnsure();
	EnterCriticalSection(&g_listenCs);
	ListenAfkSyncUnlocked();
	LeaveCriticalSection(&g_listenCs);
}

static void ListenAfkSyncUnlocked();

static void ListenRestoreSnaps() {
	for (int i = 0; i < kListenSnapCount; ++i) {
		ListenCvarSnap& s = g_listenSnaps[i];
		if (!s.saved || !s.wrote) {
			s.saved = false;
			s.wrote = false;
			s.hasMaxOk = false;
			continue;
		}
		void* var = CvarFind(s.name);
		if (var) {
			CvarPokePair(var, s.n, s.f);
			if (s.hasMaxOk) {
				void* parent = CvarParent(var);
				if (parent && PtrCommitted((uint8_t*)parent + 0x3C))
					*((uint8_t*)parent + 0x3C) = s.hasMax;
			}
			CvarWriteFlags(var, s.flags);
		}
		s.saved = false;
		s.wrote = false;
		s.hasMaxOk = false;
	}
}

static void ListenRestoreHostTick() {
	if (!g_hostTickSavedOk) return;
	// Never poke interval while a map is running — that launches the player.
	if (EngInGame()) return;
	const float want = (g_hostTickSavedOk && g_hostTickSaved >= 0.007f && g_hostTickSaved <= 0.05f)
		? g_hostTickSaved : (1.f / 30.f);
	if (!g_hostTickInterval || !PtrCommitted(g_hostTickInterval)) return;
	ListenPokeFloat(g_hostTickInterval, want);
	g_listenAppliedTick = (int)(1.f / want + 0.5f);
	g_hostTickSavedOk = false;
}

static void ListenRestore(const char* why) {
	if (!g_listenMutated) return;
	ListenCsEnsure();
	EnterCriticalSection(&g_listenCs);
	if (!g_listenMutated) {
		LeaveCriticalSection(&g_listenCs);
		return;
	}
	ListenAfkRestoreUnlocked(why);
	LocalPlayRestore(why);
	ListenMuteDirectorFlowSpam(false);
	ListenRestoreAirAccel(why);
	ListenRestoreSnaps();
	ListenRestoreHostTick();
	g_listenMutated = false;
	g_listenDirty = false;
	LeaveCriticalSection(&g_listenCs);
	Log("listen: restored (%s)", why ? why : "?");
}

bool ListenLocalOptsWanted() {
	return g_optLocalTick != 0 || g_optLocalNb != 0 || g_optLocalAllow0Lerp || g_optLocalLerp >= 0
		|| g_optLocalIdleSolo || g_optLocalIdleNoDelay
		|| g_optLocalAa != 10
		|| g_optLocalCharChange
		|| g_optLocalPausable;
}

static bool ListenWhyWritesTick(const char* why) {
	if (why && strcmp(why, "menu") == 0)
		return !EngInGame();
	if (why && (strcmp(why, "levelinit") == 0 || strcmp(why, "preentity") == 0
		|| strcmp(why, "server-levelinit") == 0))
		return true;
	return !EngInGame();
}

static bool ListenWriteTickNow(int tick, const char* why) {
	(void)why;
	return ListenWriteHostTick(tick, true);
}

static void ListenApply(const char* why) {
	if (!ListenDetectHost())
		return;
	ListenCsEnsure();
	EnterCriticalSection(&g_listenCs);
	if (!ListenDetectHost()) {
		LeaveCriticalSection(&g_listenCs);
		return;
	}
	if (!ListenLocalOptsWanted() && !g_listenMutated) {
		g_listenDirty = false;
		LeaveCriticalSection(&g_listenCs);
		return;
	}
	if (g_optLocalTick != 0) {
		if (ListenWhyWritesTick(why)) {
			if (!ListenWriteTickNow(g_optLocalTick, why))
				Log("listen: tick unlock unavailable (cvars only) want=%d", g_optLocalTick);
			ListenApplyRates(g_optLocalTick);
		} else if (g_listenAppliedTick != g_optLocalTick) {
			Log("listen: tick %d queued until map change (now ~%d)", g_optLocalTick, g_listenAppliedTick);
		} else {
			ListenApplyRates(g_optLocalTick);
		}
	} else if (g_listenAppliedTick > 0 && g_hostTickSavedOk) {
		// 不改：若本会话曾写过 tick，恢复快照；从未动过则完全不碰
		if (!ListenWhyWritesTick(why)) {
			Log("listen: tick leave queued until map change (now ~%d)", g_listenAppliedTick);
		} else {
			ListenRestoreHostTick();
			static const char* kRate[] = {
				"sv_minrate", "sv_maxrate", "sv_mincmdrate", "sv_maxcmdrate",
				"sv_minupdaterate", "sv_maxupdaterate", "net_splitpacket_maxrate",
				"net_splitrate", "cl_updaterate", "cl_cmdrate", "rate", "fps_max",
				nullptr
			};
			for (int i = 0; kRate[i]; ++i) {
				ListenCvarSnap* s = ListenSnapFind(kRate[i]);
				if (!s || !s->saved || !s->wrote) continue;
				void* var = CvarFind(s->name);
				if (var) {
					CvarPokePair(var, s->n, s->f);
					if (s->hasMaxOk) {
						void* parent = CvarParent(var);
						if (parent && PtrCommitted((uint8_t*)parent + 0x3C))
							*((uint8_t*)parent + 0x3C) = s->hasMax;
					}
					CvarWriteFlags(var, s->flags);
				}
				s->wrote = false;
			}
		}
	}
	float nbFreq = 0.f;
	if (ListenNbWantedFreq(&nbFreq))
		ListenApplyNb();
	else {
		static const char* kNb[] = { "nb_update_frequency", "nb_update_framelimit", nullptr };
		ListenLocalRestoreNamed(kNb);
	}
	if (g_optLocalAllow0Lerp)
		ListenApplyAllow0Lerp();
	else {
		static const char* kAllow[] = {
			"sv_client_min_interp_ratio", "sv_client_max_interp_ratio", nullptr
		};
		ListenLocalRestoreNamed(kAllow);
	}
	if (g_optLocalLerp >= 0)
		ListenApplyLerp();
	else {
		static const char* kLerp[] = { "cl_interp", "cl_interp_ratio", nullptr };
		ListenLocalRestoreNamed(kLerp);
	}
	if (g_optLocalIdleSolo)
		ListenApplyIdleBotAllow();
	else {
		static const char* kIdleBot[] = { "sb_all_bot_game", "allow_all_bot_survivor_team", nullptr };
		ListenLocalRestoreNamed(kIdleBot);
	}
	ListenApplyPausable();
	ListenApplyAirAccel();
	ListenMuteDirectorFlowSpam(g_optLocalIdleSolo);
	ListenAfkSyncUnlocked();
	g_listenDirty = false;
	LeaveCriticalSection(&g_listenCs);
	LocalPlaySync(why);
	Log("listen: apply (%s) host=1 tick=%d nb=%d freq=%.4f allow0=%d lerp=%d idle=%d/%d aa=%d pause=%d mutated=%d",
		why ? why : "?", g_optLocalTick, g_optLocalNb, nbFreq,
		g_optLocalAllow0Lerp ? 1 : 0, g_optLocalLerp,
		g_optLocalIdleSolo ? 1 : 0, g_optLocalIdleNoDelay ? 1 : 0, g_optLocalAa,
		g_optLocalPausable ? 1 : 0, g_listenMutated ? 1 : 0);
}

// IServerGameDLL::LevelInit runs only in THIS process when it is hosting.
// Do not wait for loopback netchan — that is too late, NextBots already spawned.
static void ListenApplyServerBoot(const char* why) {
	ListenCsEnsure();
	EnterCriticalSection(&g_listenCs);
	if (g_optLocalTick != 0) {
		if (!ListenWriteHostTick(g_optLocalTick, true))
			Log("listen: tick unlock unavailable (cvars only) want=%d", g_optLocalTick);
		ListenApplyRates(g_optLocalTick);
	}
	float nbFreq = 0.f;
	if (ListenNbWantedFreq(&nbFreq))
		ListenApplyNb();
	if (g_optLocalAllow0Lerp)
		ListenApplyAllow0Lerp();
	if (g_optLocalLerp >= 0)
		ListenApplyLerp();
	if (g_optLocalIdleSolo)
		ListenApplyIdleBotAllow();
	if (g_optLocalPausable)
		ListenLocalCvarWriteInt("sv_pausable", 1);
	ListenAfkSyncUnlocked();
	ListenMuteDirectorFlowSpam(g_optLocalIdleSolo);
	g_listenDirty = false;
	LeaveCriticalSection(&g_listenCs);
	LocalPlaySync(why);
	Log("listen: apply (%s) boot tick=%d nb=%d freq=%.4f allow0=%d lerp=%d idle=%d/%d aa=%d pause=%d",
		why ? why : "?", g_optLocalTick, g_optLocalNb, nbFreq,
		g_optLocalAllow0Lerp ? 1 : 0, g_optLocalLerp,
		g_optLocalIdleSolo ? 1 : 0, g_optLocalIdleNoDelay ? 1 : 0, g_optLocalAa,
		g_optLocalPausable ? 1 : 0);
}

void ListenPump() {
	if (!g_run.load(std::memory_order_relaxed))
		return;
	// Worker must not call engine APIs once Paint owns the game thread.
	if (g_paintTid && GetCurrentThreadId() != g_paintTid)
		return;
	const DWORD now = GetTickCount();
	static DWORD s_listenAt = 0;
	const bool due = g_listenDirty || !s_listenAt || (now - s_listenAt >= 100);
	if (!due) {
		if (g_listenHost.load(std::memory_order_relaxed))
			ListenApplyAirAccel();
		return;
	}
	s_listenAt = now;
	// server.dll gone: drop AFK/listen binary patches (module memory invalid). Do not
	// return early — lobby still needs ListenWriteHostTick / remote restore paths.
	// Module presence changes are sampled with the rest of ListenPump at 10 Hz;
	// there is no reason to take the loader path on every rendered frame.
	if (!GetModuleHandleA("server.dll")) {
		if (g_afkResolved || g_afkInputDetoured || g_listenMutated) {
			ListenAfkRestore("no-server");
			ListenCsEnsure();
			EnterCriticalSection(&g_listenCs);
			AfkForgetSlots();
			g_afkServerMod = nullptr;
			g_afkResolveFail = false;
			LeaveCriticalSection(&g_listenCs);
			LocalPlayRestore("no-server");
			ListenRestore("no-server");
		}
		g_listenMapHost.store(false, std::memory_order_relaxed);
		g_listenServerSimLive.store(false, std::memory_order_relaxed);
	}
	EnsureServerGameHooks();
	const bool connected = (g_paintTid && GetCurrentThreadId() == g_paintTid)
		? g_paintConnected.load(std::memory_order_relaxed)
		: (g_engine && EngConnected());
	if (!connected) {
		g_listenMapHost.store(false, std::memory_order_relaxed);
		g_listenServerSimLive.store(false, std::memory_order_relaxed);
		g_listenSimPrevTick.store(-1, std::memory_order_relaxed);
	}
	ListenNoteServerSim();
	const bool host = ListenDetectHost();
	const bool was = g_listenHost.exchange(host, std::memory_order_relaxed);
	if (!host) {
		if (connected) {
			if (was || g_listenMutated) {
				ListenAfkRestore(was ? "left-listen" : "remote");
				LocalPlayRestore(was ? "left-listen" : "remote");
				ListenMuteDirectorFlowSpam(false);
				if (g_listenMutated)
					ListenRestore(was ? "left-listen" : "not-listen");
			}
			// A running map may have deferred the tick restore. Keep its snapshot
			// until the existing !EngInGame safe window; never force it in-game.
			if (g_hostTickSavedOk && !EngInGame()) {
				ListenCsEnsure();
				EnterCriticalSection(&g_listenCs);
				ListenRestoreHostTick();
				LeaveCriticalSection(&g_listenCs);
			}
		} else {
			// Lobby / map load: netchan may briefly look non-host — keep AFK patches.
			if (!(g_optLocalIdleSolo || g_optLocalIdleNoDelay))
				ListenAfkRestore("opts-off-lobby");
			ListenCsEnsure();
			EnterCriticalSection(&g_listenCs);
			if (g_optLocalTick != 0)
				ListenWriteHostTick(g_optLocalTick, false);
			else if (g_hostTickSavedOk)
				ListenRestoreHostTick();
			LeaveCriticalSection(&g_listenCs);
		}
		return;
	}
	if (!was)
		g_listenDirty = true;
	if (!was)
		ListenLogDetect("!entered");
	if (g_listenDirty || (ListenLocalOptsWanted() && !g_listenMutated))
		ListenApply(was ? "pump" : "entered-listen");
	if (g_paintInGame.load(std::memory_order_relaxed))
		ListenApplyAirAccel();
}

void ListenOnLevelInit() {
	if (!ListenDetectHost()) {
		ListenRestore("levelinit-remote");
		return;
	}
	g_listenHost.store(true, std::memory_order_relaxed);
	g_listenDirty = true;
	g_aaCmdApplied = -1;
	ListenApply("levelinit");
	// Map-load is the reliable window for L4D1 survivor models on L4D2 campaigns.
	// Only when character-change is enabled — otherwise skips (avoids FPS cost).
	if (g_optLocalCharChange)
		LocalPlayPrecacheAllSurvivors("levelinit");
}

void ListenMarkDirty() {
	g_listenDirty = true;
	if (ListenDetectHost())
		ListenApply("menu");
}

static constexpr int kGlobalsPEdictsOff = 0x58;
static constexpr int kEdictStride = 0x10;
static constexpr int kEntEdictOff = 0x28;
static constexpr int kSpawnVmt = 24;
static constexpr int kSetModelVmt = 27;

static void* LocalPlayGetGlobals() {
	void* pim = GetIface("server.dll", "PlayerInfoManager002");
	if (!pim || !IfaceAlive(pim)) return nullptr;
	using Fn = void*(__thiscall*)(void*);
	auto fn = (Fn)VGet(pim, 1);
	if (!fn || !IsExec((void*)fn)) return nullptr;
	return fn(pim);
}

static void* LocalPlayServerGameEnts() {
	void* sge = GetIface("server.dll", "ServerGameEnts001");
	return (sge && IfaceAlive(sge)) ? sge : nullptr;
}

static void* LocalPlayEdictToEntity(void* edict) {
	if (!edict || !PtrCommitted(edict)) return nullptr;
	void* sge = LocalPlayServerGameEnts();
	if (!sge) return nullptr;
	using Fn = void*(__thiscall*)(void*, void*);
	auto fn = (Fn)VGet(sge, 4);
	if (!fn || !IsExec((void*)fn)) return nullptr;
	void* ent = fn(sge, edict);
	return (ent && PtrCommitted(ent)) ? ent : nullptr;
}

static void* LocalPlayEntityToEdict(void* ent) {
	if (!ent || !PtrCommitted(ent)) return nullptr;
	void* sge = LocalPlayServerGameEnts();
	if (!sge) return nullptr;
	using Fn = void*(__thiscall*)(void*, void*);
	auto fn = (Fn)VGet(sge, 3);
	if (!fn || !IsExec((void*)fn)) return nullptr;
	void* ed = fn(sge, ent);
	return (ed && PtrCommitted(ed)) ? ed : nullptr;
}

static void* LocalPlayServerPlayer(int idx) {
	if (idx < 1 || idx > 64) return nullptr;
	uint8_t* g = (uint8_t*)LocalPlayGetGlobals();
	if (!g || !PtrCommitted(g + kGlobalsPEdictsOff + 4)) return nullptr;
	uint8_t* arr = *(uint8_t**)(g + kGlobalsPEdictsOff);
	if (!arr || !PtrCommitted(arr)) return nullptr;
	void* ed = arr + idx * kEdictStride;
	if (!PtrCommitted(ed)) return nullptr;
	void* ent = LocalPlayEdictToEntity(ed);
	if (!ent) return nullptr;
	void* edFromEnt = nullptr;
	if (PtrCommitted((uint8_t*)ent + kEntEdictOff))
		edFromEnt = *(void**)((uint8_t*)ent + kEntEdictOff);
	void* edRound = LocalPlayEntityToEdict(ent);
	if (edFromEnt != ed && edRound != ed) return nullptr;
	void** vt = *(void***)ent;
	if (!vt || !IsExec(vt[kSpawnVmt]) || !IsExec(vt[kSetModelVmt]))
		return nullptr;
	return ent;
}

static int __fastcall Hooked_ServerOnTakeDamage(void* self, void* edx, void* info) {
	// Server game thread. Keep this path tiny: flag + one int read, then original.
	if (g_localNoFallHookActive.load(std::memory_order_relaxed) && info) {
		int bits = 0;
		if (skmem::Copy(&bits, (const uint8_t*)info + kTakeDamageTypeOff, sizeof(bits))
			&& (bits & kDmgFall))
			return 1; // Same as SDKHooks Plugin_Handled: do not apply fall damage.
	}
	if (g_origServerOnTakeDamage)
		return g_origServerOnTakeDamage(self, edx, info);
	return 0;
}

void LocalNoFallUnhook() {
	g_localNoFallHookActive.store(false, std::memory_order_relaxed);
	if (!g_localNoFallVt || !g_origServerOnTakeDamage) return;
	if (PtrCommitted(&g_localNoFallVt[kServerOnTakeDamageVmt])
		&& g_localNoFallVt[kServerOnTakeDamageVmt] == (void*)&Hooked_ServerOnTakeDamage)
		VtProtectWrite(&g_localNoFallVt[kServerOnTakeDamageVmt], (void*)g_origServerOnTakeDamage, nullptr);
	g_localNoFallVt = nullptr;
	g_origServerOnTakeDamage = nullptr;
	g_localNoFallWanted = false;
}

static bool LocalNoFallHookInstall() {
	const int idx = g_engine ? EngLocal() : 0;
	void* ent = LocalPlayServerPlayer(idx);
	if (!ent) return false;
	void** vt = *(void***)ent;
	if (!vt || !PtrCommitted(&vt[kServerOnTakeDamageVmt]) || !PtrCommitted(&vt[kSpawnVmt]))
		return false;
	if (!IsExec(vt[kSpawnVmt])) return false;
	void* slot = vt[kServerOnTakeDamageVmt];
	if (slot == (void*)&Hooked_ServerOnTakeDamage) {
		g_localNoFallVt = vt;
		return g_origServerOnTakeDamage != nullptr;
	}
	if (!slot || !IsExec(slot)) return false;
	if (g_localNoFallVt && g_localNoFallVt != vt)
		LocalNoFallUnhook();
	void* prev = nullptr;
	if (!VtProtectWrite(&vt[kServerOnTakeDamageVmt], (void*)&Hooked_ServerOnTakeDamage, &prev))
		return false;
	if (!prev || !IsExec(prev) || prev == (void*)&Hooked_ServerOnTakeDamage) {
		VtProtectWrite(&vt[kServerOnTakeDamageVmt], prev ? prev : slot, nullptr);
		return false;
	}
	g_origServerOnTakeDamage = (ServerOnTakeDamageFn)prev;
	g_localNoFallVt = vt;
	return true;
}

void ListenLocalNoFallSync() {
	static bool s_seenOpt = false;
	if (s_seenOpt != g_optLocalNoFall) {
		s_seenOpt = g_optLocalNoFall;
		g_localNoFallTries = 0;
		g_localNoFallNext = 0;
	}
	if (g_localNoFallMapEdge.exchange(false, std::memory_order_relaxed)) {
		LocalNoFallUnhook();
		g_localNoFallTries = 0;
		g_localNoFallNext = 0;
	}
	if (!g_optLocalNoFall) {
		if (g_localNoFallWanted || g_localNoFallVt) LocalNoFallUnhook();
		return;
	}
	if (g_localNoFallHookActive.load(std::memory_order_relaxed) && g_localNoFallVt
		&& PtrCommitted(&g_localNoFallVt[kServerOnTakeDamageVmt])
		&& g_localNoFallVt[kServerOnTakeDamageVmt] == (void*)&Hooked_ServerOnTakeDamage)
		return;
	if (g_localNoFallTries >= 8) return;
	const DWORD now = GetTickCount();
	if (g_localNoFallNext && (LONG)(now - g_localNoFallNext) < 0) return;
	const bool host = ListenDetectHost() && g_engine && EngInGame() && !EngDrawingLoading()
		&& GetModuleHandleA("server.dll");
	if (!host) {
		if (g_localNoFallVt || g_localNoFallWanted) LocalNoFallUnhook();
		else g_localNoFallHookActive.store(false, std::memory_order_relaxed);
		return;
	}
	++g_localNoFallTries;
	g_localNoFallNext = now + 500;
	if (!LocalNoFallHookInstall()) return;
	g_localNoFallWanted = true;
	g_localNoFallHookActive.store(true, std::memory_order_relaxed);
	g_localNoFallTries = 8;
	Log("localNoFall: hooked server OnTakeDamage (SDKHooks path)");
}

// Any server edict index on the listen host. Player path keeps its stricter checks.
static void* LocalPlayServerEntity(int idx) {
	if (idx < 1 || idx > 2047) return nullptr;
	uint8_t* g = (uint8_t*)LocalPlayGetGlobals();
	if (!g || !PtrCommitted(g + kGlobalsPEdictsOff + 4)) return nullptr;
	uint8_t* arr = *(uint8_t**)(g + kGlobalsPEdictsOff);
	if (!arr || !PtrCommitted(arr)) return nullptr;
	void* ed = arr + idx * kEdictStride;
	if (!PtrCommitted(ed)) return nullptr;
	return LocalPlayEdictToEntity(ed);
}

int ListenReadPlayerReserveAmmo(int playerIndex, int weaponIndex) {
	if (!ListenIsHost() || GetCurrentThreadId() != g_paintTid || !EngInGame() || EngDrawingLoading())
		return -1;
	const auto* module = reinterpret_cast<const uint8_t*>(GetModuleHandleA("server.dll"));
	if (!module) return -1;
	// Retail x86 server.dll (6c543884...). Use only the verified server layout:
	// m_iAmmo datamap/SendPropArray, m_iPrimaryAmmoType and CBaseCombatWeapon::m_hOwner.
	IMAGE_DOS_HEADER dos{};
	IMAGE_NT_HEADERS32 pe{};
	if (!skmem::Copy(&dos, module, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE
		|| dos.e_lfanew <= 0 || dos.e_lfanew > 4096
		|| !skmem::Copy(&pe, module + dos.e_lfanew, sizeof(pe))
		|| pe.Signature != IMAGE_NT_SIGNATURE || pe.FileHeader.Machine != IMAGE_FILE_MACHINE_I386
		|| pe.FileHeader.TimeDateStamp != 0x6AFCCCA0u || pe.OptionalHeader.SizeOfImage != 0x982000u)
		return -1;

	constexpr int kAmmo = 0x1874, kPrimaryAmmoType = 0x140C, kWeaponOwner = 0x13E8;
	constexpr unsigned kServerHandleIndexMask = 0xFFFu;
	void* weapon = LocalPlayServerEntity(weaponIndex);
	unsigned owner = 0;
	int type = -1;
	if (!EntRead(weapon, kWeaponOwner, &owner)
		|| (owner & kServerHandleIndexMask) != static_cast<unsigned>(playerIndex)
		|| !EntRead(weapon, kPrimaryAmmoType, &type) || type < 0 || type >= 32) return -1;
	void* player = LocalPlayServerPlayer(playerIndex);
	int reserve = -1;
	if (!EntRead(player, kAmmo + type * sizeof(int), &reserve) || reserve < 0 || reserve > 9999)
		return -1;
	return reserve;
}

bool ListenReadWitchHealth(int index, int* health, int* maximum) {
	if (!ListenIsHost() || !IsWitchClass(EntNetClassName(index))) return false;
	// Current x86 server.dll (6c543884...) CBaseEntity datamap describes
	// m_iHealth at +EC and m_iMaxHealth at +E8. Verify the descriptor
	// initializer and names before reading those fields from a server edict.
	static const bool knownHealthLayout = [] {
		auto hasField = [](const char* signature, const char* field) {
			const uintptr_t code = FindPat("server.dll", signature);
			const char* name = nullptr;
			char copy[32]{};
			return code && skmem::Copy(&name, reinterpret_cast<const void*>(code + 6), sizeof(name))
				&& skmem::CopyCStr(copy, sizeof(copy), name) && !strcmp(copy, field);
		};
		return hasField("C7 05 ?? ?? ?? ?? ?? ?? ?? ?? C7 05 ?? ?? ?? ?? EC 00 00 00 C7 05 ?? ?? ?? ?? ?? ?? ?? ?? 89 35", "m_iHealth")
			&& hasField("C7 05 ?? ?? ?? ?? ?? ?? ?? ?? C7 05 ?? ?? ?? ?? E8 00 00 00 66 A3 ?? ?? ?? ?? 8B C3 66 A3",
				"m_iMaxHealth");
	}();
	if (!knownHealthLayout) return false;
	void* entity = LocalPlayServerEntity(index);
	int current = 0, max = 0;
	if (!EntRead(entity, 0xEC, &current) || !EntRead(entity, 0xE8, &max)
		|| max <= 0 || max > 100000 || current > 100000) return false;
	*health = current > 0 ? current : 0;
	*maximum = max;
	return true;
}

static float LocalMeleeServerCurTime() {
	uint8_t* g = (uint8_t*)LocalPlayGetGlobals();
	if (g && PtrCommitted(g + 0x0C)) {
		const float t = *(const float*)(g + 0x0C);
		if (t == t && t > 0.f && t < 1.0e8f)
			return t;
	}
	return 0.f;
}

static float LocalMeleeStockPrimaryLimit(const char* stem) {
	if (!stem || !stem[0]) return -1.f;
	struct Row { const char* name; float delay; };
	// Retail update/pak01: longest stock sequence used by each script's
	// primary attacks (frames - 1) / fps. An upper bound preserves the stock
	// variants without assuming a replacement model has the same sequence IDs.
	static constexpr Row kRows[] = {
		{"baseball_bat", 0.857143f}, {"cricket_bat", 0.857143f}, {"crowbar", 0.966667f},
		{"electric_guitar", 0.925f}, {"fireaxe", 0.925f}, {"frying_pan", 1.f},
		{"golfclub", 0.828571f}, {"katana", 0.828571f}, {"knife", 0.8f},
		{"machete", 0.725f}, {"pitchfork", 1.f}, {"shovel", 1.064516f}, {"tonfa", 0.725f},
	};
	for (const Row& row : kRows) {
		if (!_stricmp(stem, row.name))
			return row.delay;
	}
	return -1.f;
}

// Server networked float write with the same change-mark path StartMeleeSwing uses.
static void LocalMeleeServerWriteFloat(void* ent, int off, float value) {
	if (!ent || off < 0 || off > 0x4000 || !(value == value)) return;
	uint8_t* e = (uint8_t*)ent;
	if (!PtrCommitted(e + off + 4)) return;
	if (e[0x64]) {
		e[0x68] |= 1;
	} else {
		void** pEdict = (void**)(e + kEntEdictOff);
		if (PtrCommitted(pEdict) && *pEdict && PtrCommitted(*pEdict))
			*(uint32_t*)*pEdict |= 0x101u;
	}
	*(float*)(e + off) = value;
}

static int LocalMeleeServerEntIndex(void* ent) {
	void* ed = LocalPlayEntityToEdict(ent);
	if (!ed) return 0;
	uint8_t* g = (uint8_t*)LocalPlayGetGlobals();
	if (!g || !PtrCommitted(g + kGlobalsPEdictsOff + 4)) return 0;
	uint8_t* arr = *(uint8_t**)(g + kGlobalsPEdictsOff);
	if (!arr || !PtrCommitted(arr)) return 0;
	const ptrdiff_t d = (uint8_t*)ed - arr;
	if (d < 0 || (d % kEdictStride) != 0) return 0;
	const int idx = (int)(d / kEdictStride);
	return (idx >= 1 && idx <= 2047) ? idx : 0;
}

// StartMeleeSwing sets this timestamp from the chosen sequence. Leave the
// swing timer, playback and player attack locks alone; the weapon field
// already replicates to its owner through DT_LocalActiveWeaponData.
static void LocalMeleeFixAfterSwing(void* serverWep, bool primary) {
	if (!primary || !g_localMeleeHookActive.load(std::memory_order_relaxed) || !serverWep)
		return;

	float next = 0.f;
	if (!EntRead(serverWep, kServerMeleeNextPrimary, &next) || !std::isfinite(next))
		return;
	const float now = LocalMeleeServerCurTime();
	if (!(now > 0.f) || next <= now)
		return;

	const int wepIdx = LocalMeleeServerEntIndex(serverWep);
	char stem[32]{};
	if (wepIdx > 0)
		TeamHudFillMeleeStem(wepIdx, stem, sizeof(stem));
	const float limit = LocalMeleeStockPrimaryLimit(stem);
	if (limit > 0.f && next > now + limit + 0.001f)
		LocalMeleeServerWriteFloat(serverWep, kServerMeleeNextPrimary, now + limit);
}

using LocalMeleeSwingFn = int(__fastcall*)(void* self, void* edx, void* player, bool primary);
static int __fastcall Hooked_LocalMeleeStartSwing(void* self, void* edx, void* player, bool primary) {
	auto* tramp = (LocalMeleeSwingFn)g_localMeleeSwingTramp;
	const int r = tramp ? tramp(self, edx, player, primary) : 0;
	LocalMeleeFixAfterSwing(self, primary);
	return r;
}

void LocalMeleeScriptTimingUnhook() {
	g_localMeleeHookActive.store(false, std::memory_order_relaxed);
	if (g_localMeleeSwingFn && g_localMeleeServerMod
		&& GetModuleHandleA("server.dll") == g_localMeleeServerMod
		&& PtrCommitted(g_localMeleeSwingFn))
		AfkWrite(g_localMeleeSwingFn, g_localMeleeSwingOrig, kLocalMeleeSwingPatchBytes);
	g_localMeleeSwingFn = nullptr;
	g_localMeleeWanted = false;
	// Keep trampoline memory for process life; server.dll reload reuses or reallocates.
}

static bool LocalMeleeScriptTimingResolve() {
	HMODULE mod = GetModuleHandleA("server.dll");
	if (!mod) return false;
	if (mod == g_localMeleeServerMod && g_localMeleeSwingFn
		&& IsExec(g_localMeleeSwingFn))
		return true;
	g_localMeleeServerMod = mod;
	g_localMeleeSwingFn = nullptr;
	// left4dhooks / WeaponHandling windows signature (wildcarded head).
	const uintptr_t swing = FindPat("server.dll",
		"55 8B EC 53 56 8B F1 8B 86 ?? ?? ?? ?? 50 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B");
	if (!swing || !IsExec((void*)swing)) {
		Log("localMelee: StartMeleeSwing pattern miss");
		return false;
	}
	const uint8_t* p = (const uint8_t*)swing;
	// Expect NextPrimary write site uses +0x13F0 on this build.
	bool sawNext = false;
	for (int i = 0; i < 0x320; ++i) {
		if (p[i] == 0xF3 && p[i + 1] == 0x0F && p[i + 2] == 0x11 && p[i + 3] == 0x86) {
			const int off = *(const int*)(p + i + 4);
			if (off == kServerMeleeNextPrimary) { sawNext = true; break; }
		}
	}
	if (!sawNext) {
		Log("localMelee: StartMeleeSwing NextPrimary +0x%X not found — refuse hook",
			kServerMeleeNextPrimary);
		return false;
	}
	g_localMeleeSwingFn = (uint8_t*)swing;
	return true;
}

static bool LocalMeleeScriptTimingHookInstall() {
	if (!LocalMeleeScriptTimingResolve() || !g_localMeleeSwingFn)
		return false;
	if (g_localMeleeSwingFn[0] != 0x55 || g_localMeleeSwingFn[1] != 0x8B || g_localMeleeSwingFn[2] != 0xEC
		|| g_localMeleeSwingFn[3] != 0x53 || g_localMeleeSwingFn[4] != 0x56
		|| g_localMeleeSwingFn[5] != 0x8B || g_localMeleeSwingFn[6] != 0xF1) {
		Log("localMelee: StartMeleeSwing head mismatch");
		return false;
	}
	if (!g_localMeleeSwingTramp) {
		auto* tramp = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
		if (!tramp) return false;
		memcpy(tramp, g_localMeleeSwingFn, kLocalMeleeSwingPatchBytes);
		tramp[kLocalMeleeSwingPatchBytes] = 0xE9;
		const intptr_t back = (intptr_t)(g_localMeleeSwingFn + kLocalMeleeSwingPatchBytes)
			- (intptr_t)(tramp + kLocalMeleeSwingPatchBytes + 5);
		const int32_t back32 = (int32_t)back;
		if ((intptr_t)back32 != back) {
			VirtualFree(tramp, 0, MEM_RELEASE);
			return false;
		}
		memcpy(tramp + kLocalMeleeSwingPatchBytes + 1, &back32, 4);
		FlushInstructionCache(GetCurrentProcess(), tramp, kLocalMeleeSwingPatchBytes + 5);
		g_localMeleeSwingTramp = tramp;
	}
	memcpy(g_localMeleeSwingOrig, g_localMeleeSwingFn, kLocalMeleeSwingPatchBytes);
	uint8_t patch[kLocalMeleeSwingPatchBytes]{0xE9};
	const intptr_t rel = (intptr_t)&Hooked_LocalMeleeStartSwing - (intptr_t)(g_localMeleeSwingFn + 5);
	const int32_t rel32 = (int32_t)rel;
	if ((intptr_t)rel32 != rel) return false;
	memcpy(patch + 1, &rel32, 4);
	patch[5] = 0x90;
	patch[6] = 0x90;
	if (!AfkWrite(g_localMeleeSwingFn, patch, kLocalMeleeSwingPatchBytes))
		return false;
	return true;
}

static void LocalMeleeScriptTimingSync() {
	static bool s_seenOpt = false;
	if (s_seenOpt != g_optLocalMeleeScriptTiming) {
		s_seenOpt = g_optLocalMeleeScriptTiming;
		g_localMeleeTries = 0;
		g_localMeleeNext = 0;
	}
	if (g_localMeleeMapEdge.exchange(false, std::memory_order_relaxed)) {
		LocalMeleeScriptTimingUnhook();
		g_localMeleeTries = 0;
		g_localMeleeNext = 0;
	}
	if (!g_optLocalMeleeScriptTiming) {
		if (g_localMeleeWanted || g_localMeleeSwingFn) LocalMeleeScriptTimingUnhook();
		return;
	}
	if (g_localMeleeHookActive.load(std::memory_order_relaxed) && g_localMeleeSwingFn
		&& g_localMeleeSwingFn[0] == 0xE9)
		return;
	if (g_localMeleeTries >= 8) return;
	const DWORD now = GetTickCount();
	if (g_localMeleeNext && (LONG)(now - g_localMeleeNext) < 0) return;
	const bool host = ListenDetectHost() && g_engine && EngInGame() && !EngDrawingLoading()
		&& GetModuleHandleA("server.dll");
	if (!host) {
		if (g_localMeleeSwingFn || g_localMeleeWanted) LocalMeleeScriptTimingUnhook();
		else g_localMeleeHookActive.store(false, std::memory_order_relaxed);
		return;
	}
	++g_localMeleeTries;
	g_localMeleeNext = now + 500;
	if (!LocalMeleeScriptTimingHookInstall()) return;
	g_localMeleeWanted = true;
	g_localMeleeHookActive.store(true, std::memory_order_relaxed);
	g_localMeleeTries = 8;
	Log("localMelee: hooked StartMeleeSwing (stock primary cooldown limit)");
}

// Paint: install/remove the listen-host StartMeleeSwing hook; closed path is O(1).
void ListenLocalMeleeScriptTimingPump() {
	LocalMeleeScriptTimingSync();
}


void ListenLocalNotifyServerLevelInit() {
	g_listenMapHost.store(true, std::memory_order_relaxed);
	g_localNoFallMapEdge.store(true, std::memory_order_relaxed);
	g_localMeleeMapEdge.store(true, std::memory_order_relaxed);
	if (g_run.load(std::memory_order_relaxed) && ListenLocalOptsWanted())
		ListenApplyServerBoot("server-levelinit");
}

void ListenLocalNotifyServerLevelShutdown() {
	ListenCsEnsure();
	EnterCriticalSection(&g_listenCs);
	if (g_optLocalTick != 0)
		ListenWriteHostTick(g_optLocalTick, false);
	LeaveCriticalSection(&g_listenCs);
	g_listenMapHost.store(false, std::memory_order_relaxed);
	g_localNoFallMapEdge.store(true, std::memory_order_relaxed);
	g_localMeleeMapEdge.store(true, std::memory_order_relaxed);
	g_listenServerSimLive.store(false, std::memory_order_relaxed);
	g_listenSimPrevTick.store(-1, std::memory_order_relaxed);
	g_listenHost.store(false, std::memory_order_relaxed);
}

void ListenLocalSettingsResetHooks() {
	g_localMeleeWanted = false;
	g_localMeleeTries = 0;
	LocalMeleeScriptTimingUnhook();
	g_localNoFallWanted = false;
	g_localNoFallTries = 0;
	LocalNoFallUnhook();
}

void ListenLocalSnapForget(const char* name) {
	ListenCvarSnap* s = ListenSnapFind(name);
	if (s) s->saved = false;
}

void ListenLocalOnNoFallMenuToggle() {
	g_localNoFallTries = 0;
	g_localNoFallNext = 0;
}

void ListenLocalOnMeleeScriptMenuToggle(bool enabled) {
	g_localMeleeTries = 0;
	g_localMeleeNext = 0;
	if (!enabled)
		LocalMeleeScriptTimingUnhook();
}

void ListenLocalCsEnsure() {
	ListenCsEnsure();
}

int ListenLocalEngineTickGuess() {
	if (g_hostTickInterval && PtrCommitted(g_hostTickInterval)) {
		const float v = *g_hostTickInterval;
		if (v >= 0.007f && v <= 0.05f)
			return (int)(1.f / v + 0.5f);
	}
	return 30;
}
