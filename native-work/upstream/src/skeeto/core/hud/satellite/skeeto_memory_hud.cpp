#include "settings/skeeto_hud_gate_settings.h"
#include "hud/satellite/skeeto_memory_hud.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "menu/pages/skeeto_memory_hud_menu.h"
#include "settings/skeeto_memory_si_settings.h"
#include "hud/satellite/skeeto_instrument_skin.h"
#include "menu/shell/skeeto_menu_page.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"

static SurfOwnedHudFont memoryHudFontSlot, memoryHudDetailFontSlot;

#include <Windows.h>
#include <Psapi.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cwchar>

extern bool g_optClientAutoClearDatacache;
static DWORD g_memoryClearDcLastAt = 0;
static bool g_memoryClearDcHaveLast = false;
static std::atomic_bool g_memoryClearDcPending{false};
static std::atomic_bool g_memoryClearDcManual{false};
static bool g_memoryDcClearing = false;
unsigned long g_memoryHudFontSmId = 0;
int g_memoryHudFontSmTall = 0;
static DWORD g_memoryHudSampleAt = 0;
static unsigned int g_memoryDcBytes = 0;
static unsigned int g_memoryDcLimitBytes = 0;
static unsigned int g_memoryDcLockedBytes = 0;
static unsigned int g_memoryLastReleasedBytes = 0;
static unsigned long long g_memoryWorkingSetBytes = 0, g_memoryPrivateBytes = 0;
static bool g_memoryHaveProcess = false;
static std::atomic_bool g_memoryFreeScanWanted{false}, g_memoryFreeScanValid{false};
static std::atomic<unsigned long long> g_memoryLargestFreeBytes{0};
static std::atomic<unsigned> g_memoryFreeScanGeneration{1}, g_memoryFreeSnapshotGeneration{0};
static unsigned long long g_memoryAvailBytes = 0;
static int g_memoryEnts = 0;
static bool g_memoryHudHaveSample = false;
static bool g_memoryHaveDc = false, g_memoryHaveAv = false, g_memoryHaveEnts = false;
// Paint-owned. Missing/unsupported cache does not suppress Windows AV or ENTS.
static int g_memoryBridgeState = 0; // 0=not resolved, 1=cache ready, 2=unavailable
static HMODULE g_memoryDcModule = nullptr;
static void* g_memoryDataCache = nullptr;
static bool g_memoryDcFaulted = false;

void MemoryHudInvalidateFont() {
	g_memoryHudFontSmId = 0;
	g_memoryHudFontSmTall = 0;
}

void MemoryHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_memoryHudAbs, &g_memoryHudOffX, &g_memoryHudOffY,
		g_memoryHudAlign, dx, dy);
}

// These are the L4D2 VDataCache003 layouts, not Source SDK 2013 IAppSystem slots.
// Verified in game 2.2.4.3 datacache.dll: GetStatus=8, Flush=13, both ret 8.
struct MemoryCacheStatus { unsigned bytes, items, lockedBytes, lockedItems, finds, hits; };
struct MemoryCacheLimits { unsigned maxBytes, maxItems, minBytes, minItems; };
static_assert(sizeof(MemoryCacheStatus) == 24 && sizeof(MemoryCacheLimits) == 16, "datacache ABI");

static void* MemoryHudMethod(void* object, int slot, HMODULE module) {
	if (!object || !module) return nullptr;
	__try {
		if (!IfaceAlive(object)) return nullptr;
		void* fn = VGet(object, slot);
		HMODULE owner = nullptr;
		if (!fn || !IsExec(fn) || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
			| GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCSTR>(fn), &owner) || owner != module) return nullptr;
		return fn;
	} __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
}

static bool MemoryHudResolveDc() {
	const HMODULE mod = GetModuleHandleA("datacache.dll");
	if (mod != g_memoryDcModule) {
		g_memoryDcModule = mod;
		g_memoryDataCache = nullptr;
		g_memoryDcFaulted = false;
		g_memoryBridgeState = 0;
	}
	if (!mod || g_memoryDcFaulted) return false;
	if (g_memoryDataCache) return true;
	__try {
		void* object = GetIface("datacache.dll", "VDataCache003");
		const auto status = static_cast<const unsigned char*>(MemoryHudMethod(object, 8, mod));
		const auto flush = static_cast<const unsigned char*>(MemoryHudMethod(object, 13, mod));
		// Guard the verified ABI before passing writable status buffers or purge args.
		static const unsigned char statusPrefix[] = {0x55,0x8B,0xEC,0x8B,0x45,0x08,0x33,0xD2,0x56};
		static const unsigned char flushPrefix[] = {0x55,0x8B,0xEC,0x56,0x8B,0xF1,0x80,0xBE,0x88,0,0,0,0};
		if (!status || !flush || memcmp(status, statusPrefix, sizeof(statusPrefix))
			|| memcmp(flush, flushPrefix, sizeof(flushPrefix))) {
			g_memoryBridgeState = 2;
			g_memoryDcFaulted = true;
			return false;
		}
		g_memoryDataCache = object;
		g_memoryBridgeState = 1;
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_memoryBridgeState = 2;
		g_memoryDcFaulted = true;
		return false;
	}
}

bool MemoryHudReadDc(unsigned* used, unsigned* limit) {
	if (g_memoryDcClearing || !MemoryHudResolveDc()) return false;
	__try {
		using Fn = void(__thiscall*)(void*, MemoryCacheStatus*, MemoryCacheLimits*);
		auto fn = reinterpret_cast<Fn>(MemoryHudMethod(g_memoryDataCache, 8, g_memoryDcModule));
		if (!fn) return false;
		MemoryCacheStatus status{};
		MemoryCacheLimits limits{};
		fn(g_memoryDataCache, &status, &limits);
		if (limits.maxBytes < 16u * 1024u * 1024u || limits.maxBytes == 0xFFFFFFFFu
			) return false;
		g_memoryDcLockedBytes = status.lockedBytes > status.bytes ? status.bytes : status.lockedBytes;
		*used = status.bytes;
		*limit = limits.maxBytes;
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_memoryDcFaulted = true;
		g_memoryBridgeState = 2;
		return false;
	}
}

static bool MemoryHudReadEnts(int* count) {
	const HMODULE mod = GetModuleHandleA("client.dll");
	__try {
		// VClientEntityList003::NumberOfEntities(true), slot 5, ret 4.
		using Fn = int(__thiscall*)(void*, bool);
		auto fn = reinterpret_cast<Fn>(MemoryHudMethod(g_entlist, 5, mod));
		if (!fn) return false;
		static const unsigned char prefix[] = {0x55,0x8B,0xEC,0x80,0x7D,0x08,0x01};
		if (memcmp(reinterpret_cast<const void*>(fn), prefix, sizeof(prefix))) return false;
		const int value = fn(g_entlist, true);
		if (value < 0 || value > 65536) return false;
		*count = value;
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void MemoryHudSetScanWanted(bool wanted) {
	// Only the game/Paint thread changes the requested lifecycle.
	if (g_memoryFreeScanWanted.load(std::memory_order_relaxed) != wanted) {
		g_memoryFreeScanGeneration.fetch_add(1, std::memory_order_acq_rel);
		g_memoryFreeScanWanted.store(wanted, std::memory_order_release);
		g_memoryFreeScanValid.store(false, std::memory_order_release);
	}
	if (!wanted) g_memoryFreeScanValid.store(false, std::memory_order_release);
}

static bool MemoryHudHaveFreeSnapshot() {
	return g_memoryFreeScanWanted.load(std::memory_order_acquire)
		&& g_memoryFreeScanValid.load(std::memory_order_acquire)
		&& g_memoryFreeSnapshotGeneration.load(std::memory_order_acquire)
			== g_memoryFreeScanGeneration.load(std::memory_order_acquire);
}

void MemoryHudClearSample() {
	MemoryHudSetScanWanted(false);
	g_memoryHudHaveSample = false;
	g_memoryHaveDc = g_memoryHaveAv = g_memoryHaveEnts = false;
	g_memoryHaveProcess = false;
	g_memoryHudSampleAt = 0;
	g_memoryDcBytes = g_memoryDcLimitBytes = 0;
	g_memoryDcLockedBytes = 0;
	g_memoryAvailBytes = 0;
	g_memoryEnts = 0;
}

static bool MemoryHudPressure(unsigned used, unsigned limit, unsigned long long avail) {
	return avail < 300ull * 1048576ull
		|| (limit != 0 && 10ull * used >= 9ull * limit);
}

void MemoryHudWorkerPump() {
	// Existing worker only: Windows queries, no game interfaces or entity access.
	static bool active = false, haveCompleted = false;
	static DWORD completedAt = 0;
	static unsigned generation = 0;
	static unsigned long long cursor = 0, ceiling = 0, largest = 0;
	const unsigned requested = g_memoryFreeScanGeneration.load(std::memory_order_acquire);
	if (requested != generation) {
		generation = requested;
		active = haveCompleted = false;
		g_memoryFreeScanValid.store(false, std::memory_order_release);
	}
	if (!g_memoryFreeScanWanted.load(std::memory_order_acquire)) {
		active = haveCompleted = false;
		g_memoryFreeScanValid.store(false, std::memory_order_release);
		return;
	}
	const DWORD started = GetTickCount();
	if (!active) {
		if (haveCompleted && started - completedAt < 30000u) return;
		SYSTEM_INFO info{};
		GetSystemInfo(&info);
		ceiling = reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress);
		cursor = largest = 0;
		active = true;
	}
	for (int i = 0; i < 64; ++i) {
		if (!g_memoryFreeScanWanted.load(std::memory_order_acquire)
			|| g_memoryFreeScanGeneration.load(std::memory_order_acquire) != generation) {
			active = haveCompleted = false;
			return;
		}
		MEMORY_BASIC_INFORMATION region{};
		const SIZE_T read = VirtualQuery(reinterpret_cast<const void*>(static_cast<uintptr_t>(cursor)),
			&region, sizeof(region));
		const unsigned long long next = reinterpret_cast<uintptr_t>(region.BaseAddress)
			+ static_cast<unsigned long long>(region.RegionSize);
		if (read != sizeof(region) || region.RegionSize == 0 || next <= cursor) {
			active = false;
			haveCompleted = true;
			completedAt = GetTickCount();
			g_memoryFreeScanValid.store(false, std::memory_order_release);
			return;
		}
		if (region.State == MEM_FREE && region.RegionSize > largest) largest = region.RegionSize;
		cursor = next;
		if (cursor > ceiling) {
			active = false;
			haveCompleted = true;
			completedAt = GetTickCount();
			if (g_memoryFreeScanWanted.load(std::memory_order_acquire)
				&& g_memoryFreeScanGeneration.load(std::memory_order_acquire) == generation) {
				g_memoryLargestFreeBytes.store(largest, std::memory_order_relaxed);
				g_memoryFreeSnapshotGeneration.store(generation, std::memory_order_release);
				g_memoryFreeScanValid.store(true, std::memory_order_release);
			}
			return;
		}
		if (GetTickCount() - started >= 2u) return;
	}
}

static void MemoryHudSample() {
	if (g_memoryDcClearing) return;
	const DWORD now = GetTickCount();
	if (g_memoryHudSampleAt && now - g_memoryHudSampleAt < 1000u) return;
	g_memoryHudSampleAt = now;
	g_memoryHaveDc = MemoryHudReadDc(&g_memoryDcBytes, &g_memoryDcLimitBytes);
	MEMORYSTATUSEX mem{};
	mem.dwLength = sizeof(mem);
	g_memoryHaveAv = GlobalMemoryStatusEx(&mem) != FALSE;
	if (g_memoryHaveAv) g_memoryAvailBytes = mem.ullAvailVirtual;
	g_memoryHaveEnts = g_optMemoryHud && MemoryHudReadEnts(&g_memoryEnts);
	g_memoryHaveProcess = false;
	if (g_optMemoryHud && g_memoryHudInfo) {
		PROCESS_MEMORY_COUNTERS_EX process{};
		process.cb = sizeof(process);
		g_memoryHaveProcess = GetProcessMemoryInfo(GetCurrentProcess(),
			reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&process), sizeof(process)) != FALSE;
		if (g_memoryHaveProcess) {
			g_memoryWorkingSetBytes = process.WorkingSetSize;
			g_memoryPrivateBytes = process.PrivateUsage;
		}
	}
	g_memoryHudHaveSample = g_memoryHaveDc || g_memoryHaveAv || g_memoryHaveEnts;
	if (g_optClientAutoClearDatacache && g_memoryHaveDc && g_memoryHaveAv
		&& (!g_memoryClearDcHaveLast || now - g_memoryClearDcLastAt >= 600000u)
		&& MemoryHudPressure(g_memoryDcBytes, g_memoryDcLimitBytes, g_memoryAvailBytes))
		g_memoryClearDcPending.store(true, std::memory_order_release);
}

void MemoryHudCompact(wchar_t (&out)[96]) {
	wchar_t dc[32] = L"--", av[32] = L"--";
	if (g_memoryHaveDc) swprintf_s(dc,L"%u/%u",g_memoryDcBytes >> 20,g_memoryDcLimitBytes >> 20);
	if (g_memoryHaveAv) swprintf_s(av,L"%llu",static_cast<unsigned long long>(g_memoryAvailBytes >> 20));
	swprintf_s(out,L"DC  %s    AV  %s MB",dc,av);
}

void MemoryHudTick() {
	if (!g_optMemoryHud && !SignalEnabled(SigMemory) && !g_optClientAutoClearDatacache
		&& !g_memoryClearDcManual.load(std::memory_order_acquire)
		&& !g_memoryHudHaveSample && !g_memoryHudSampleAt) {
		MemoryHudSetScanWanted(false);
		return;
	}
	const bool valid = SkeetoFeaturesOn() && g_engine && EngInGame() && !EngDrawingLoading();
	const bool detailed = valid && g_optMemoryHud && g_memoryHudInfo;
	MemoryHudSetScanWanted(detailed);
	if (!valid || (!g_optMemoryHud && !SignalEnabled(SigMemory) && !g_optClientAutoClearDatacache)) {
		g_memoryClearDcPending.store(false, std::memory_order_release);
		if (!valid && g_memoryClearDcManual.exchange(false, std::memory_order_acq_rel))
			ConEcho("datacache: unavailable while disconnected, loading or Skeeto is disabled");
		if (g_memoryHudHaveSample || g_memoryHudSampleAt) MemoryHudClearSample();
		return;
	}
	MemoryHudSample();
}

static bool MemoryHudFlushDc(unsigned* released) {
	if (!MemoryHudResolveDc()) return false;
	__try {
		using Fn = unsigned(__thiscall*)(void*, bool, bool);
		auto fn = reinterpret_cast<Fn>(MemoryHudMethod(g_memoryDataCache, 13, g_memoryDcModule));
		if (!fn) return false;
		// Never force eviction of locked resources. Engine notifications remain enabled.
		*released = fn(g_memoryDataCache, true, true);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_memoryDcFaulted = true;
		g_memoryBridgeState = 2;
		return false;
	}
}

void MemoryDatacachePump() {
	if (g_memoryDcClearing) return;
	const bool manual = g_memoryClearDcManual.exchange(false, std::memory_order_acq_rel);
	const bool automatic = g_memoryClearDcPending.exchange(false, std::memory_order_acq_rel)
		&& g_optClientAutoClearDatacache;
	if (!manual && !automatic) return;
	if (!SkeetoFeaturesOn() || !g_engine || !EngInGame() || EngDrawingLoading()
		|| g_hudPostMissionQuiet) {
		if (manual) ConEcho("datacache: unavailable while disconnected, loading or Skeeto is disabled");
		return;
	}
	const DWORD now = GetTickCount();
	if (g_memoryClearDcHaveLast && now - g_memoryClearDcLastAt < (manual ? 5000u : 600000u)) {
		if (manual) ConEcho("datacache: please wait at least 5 seconds between manual clears");
		return;
	}
	unsigned used = 0, limit = 0;
	if (!MemoryHudReadDc(&used, &limit)) {
		if (manual) ConEcho("datacache: game interface unavailable; no cleanup performed");
		return;
	}
	if (!manual) {
		MEMORYSTATUSEX mem{};
		mem.dwLength = sizeof(mem);
		if (!GlobalMemoryStatusEx(&mem) || !MemoryHudPressure(used, limit, mem.ullAvailVirtual)) return;
	}
	g_memoryDcClearing = true;
	unsigned released = 0;
	const bool ok = MemoryHudFlushDc(&released);
	g_memoryDcClearing = false;
	g_memoryClearDcPending.store(false, std::memory_order_release);
	if (!ok) {
		if (manual) ConEcho("datacache: cleanup failed; no forced eviction attempted");
		return;
	}
	g_memoryLastReleasedBytes = released;
	g_memoryClearDcLastAt = GetTickCount();
	g_memoryClearDcHaveLast = true;
	g_memoryHudSampleAt = 0;
	if (manual) {
		char message[128];
		snprintf(message, sizeof(message), "datacache: released %.1f MB of unlocked cache", released / 1048576.0);
		ConEcho(message);
	}
	Log("datacache: cleared unlocked cache, released=%u manual=%d", released, manual ? 1 : 0);
}

void MemoryHudCmdClearDatacache(int*) {
	// Command callbacks only enqueue; the game/Paint thread owns the cache operation.
	g_memoryClearDcManual.store(true, std::memory_order_release);
}

static COLORREF MemoryHudRatioColor(float value, float warn, float danger,
	bool highIsBad, COLORREF safeColor) {
	const bool bad = highIsBad ? value >= danger : value <= danger;
	const bool mid = highIsBad ? value >= warn : value <= warn;
	if (bad) return RGB(255, 86, 72);
	if (mid) return RGB(248, 194, 88);
	return safeColor;
}

struct MemoryHudRow {
	const wchar_t* label;
	wchar_t value[128];
	COLORREF base, color;
	const wchar_t* secondLabel;
	wchar_t secondValue[64];
};

static int MemoryHudBuildRows(MemoryHudRow (&rows)[7], bool preview) {
	const bool fake = preview && !g_optMemoryHud;
	const bool haveDc = g_memoryHaveDc || fake, haveAv = g_memoryHaveAv || fake;
	const bool haveEnts = g_memoryHaveEnts || fake;
	const unsigned dc = g_memoryHaveDc ? g_memoryDcBytes : 124u * 1048576u;
	const unsigned limit = g_memoryHaveDc ? g_memoryDcLimitBytes : 2048u * 1048576u;
	const double avMb = g_memoryHaveAv ? g_memoryAvailBytes / 1048576.0 : 512.0;
	const int ents = g_memoryHaveEnts ? g_memoryEnts : 901;
	const COLORREF muted = RGB(170, 180, 184);
	rows[0].label = L"DC"; rows[0].base = RGB(92, 206, 244);
	rows[1].label = L"AV"; rows[1].base = RGB(123, 218, 159);
	rows[2].label = L"ENTS"; rows[2].base = RGB(190, 166, 242);
	for (int i = 0; i < 7; ++i) rows[i].color = muted;
	if (haveDc) {
		swprintf_s(rows[0].value, L"%.0f/%.0f MB", dc / 1048576.0, limit / 1048576.0);
		rows[0].color = MemoryHudRatioColor(limit ? float(dc) / limit : 0.f,
			0.70f, 0.90f, true, rows[0].base);
	} else wcsncpy_s(rows[0].value, g_memoryBridgeState == 2
		? UiText(UiId::Text_aadd0ea4, L"N/A") : UiText(UiId::Text_c57f260f, L"WAIT"), _TRUNCATE);
	if (haveAv) {
		swprintf_s(rows[1].value, L"%.0f MB", avMb);
		rows[1].color = MemoryHudRatioColor(float(avMb), 512.f, 256.f, false, rows[1].base);
	} else wcscpy_s(rows[1].value, L"--");
	if (haveEnts) {
		swprintf_s(rows[2].value, L"%d", ents);
		rows[2].color = MemoryHudRatioColor(float(ents), 1500.f, 1850.f, true, rows[2].base);
	} else wcscpy_s(rows[2].value, L"--");
	if (!g_memoryHudInfo) return 3;
	rows[5] = rows[2];
	rows[2] = rows[1];
	rows[1].label = UiText(UiId::MemoryCacheLocked, L"锁定");
	rows[1].base = RGB(128, 191, 214);
	rows[1].secondLabel = UiText(UiId::MemoryCacheUnlocked, L"未锁定");
	wcscpy_s(rows[1].secondValue, L"--");
	rows[3].label = UiText(UiId::MemoryLargestFree, L"最大连续内存");
	rows[3].base = RGB(148, 204, 169);
	rows[4].label = UiText(UiId::MemoryProcessPair, L"实际占用");
	rows[4].base = RGB(255, 255, 255);
	rows[4].secondLabel = UiText(UiId::MemoryPrivateCommit, L"私有提交");
	wcscpy_s(rows[4].secondValue, L"--");
	rows[6].label = UiText(UiId::MemoryLastClear, L"CLR");
	rows[6].base = RGB(157, 177, 194);
	wcscpy_s(rows[1].value, L"--");
	wcscpy_s(rows[3].value, L"--");
	wcscpy_s(rows[4].value, L"--");
	if (haveDc) {
		const unsigned locked = fake ? 32u * 1048576u : g_memoryDcLockedBytes;
		const unsigned unlocked = dc > locked ? dc - locked : 0;
		swprintf_s(rows[1].value, L"%.0f MB", locked / 1048576.0);
		swprintf_s(rows[1].secondValue, L"%.0f MB", unlocked / 1048576.0);
		rows[1].color = rows[1].base;
	}
	if (MemoryHudHaveFreeSnapshot() || fake) {
		const double largest = fake ? 256.0 : g_memoryLargestFreeBytes.load(std::memory_order_relaxed) / 1048576.0;
		swprintf_s(rows[3].value, L"%.0f MB", largest);
		rows[3].color = MemoryHudRatioColor(float(largest), 256.f, 128.f, false, rows[3].base);
	}
	if (g_memoryHaveProcess || fake) {
		const double ram = fake ? 850.0 : g_memoryWorkingSetBytes / 1048576.0;
		const double commit = fake ? 1100.0 : g_memoryPrivateBytes / 1048576.0;
		swprintf_s(rows[4].value, L"%.0f MB", ram);
		swprintf_s(rows[4].secondValue, L"%.0f MB", commit);
		rows[4].color = rows[4].base;
	}
	if (g_memoryClearDcHaveLast || fake) {
		const double released = fake ? 96.0 : g_memoryLastReleasedBytes / 1048576.0;
		const unsigned seconds = fake ? 45 : (GetTickCount() - g_memoryClearDcLastAt) / 1000u;
		swprintf_s(rows[6].value, UiText(UiId::MemoryClearHistory, L"%.0f MB / %us"), released, seconds);
		rows[6].color = rows[6].base;
	} else wcsncpy_s(rows[6].value, UiText(UiId::MemoryNeverCleared, L"--"), _TRUNCATE);
	return 7;
}

// Fixed, bounded line mapping; labels stay next to their values in both styles.
void MemoryHudPaintLayout(int sw, int sh, bool preview, bool compact) {
	const int sc = HudClampScale(g_memoryHudScale);
	const int mainPx = HudScalePx(g_memoryHudLayoutFont, sc);
	const unsigned long font = HudAcquireLayoutFont(mainPx, memoryHudFontSlot, 700);
	if (!font) return;
	MemoryHudRow rows[7]{};
	const int count = MemoryHudBuildRows(rows, preview);
	const bool detailed = count == 7;
	const int left[5] = { 0, detailed ? 1 : 1, 2, 3, 4 };
	const int right[5] = { detailed ? 6 : -1, detailed ? -1 : 2, detailed ? 5 : -1, -1, -1 };
	const int lines = detailed ? 5 : 2;
	const int pad = HudScalePx(8, sc), gap = SurfTextWFont(font, L" ");
	const int pairGap = SurfTextWFont(font, L"  ");
	const int rowH = mainPx + HudScalePx(compact ? 2 : 4, sc);
	const int titleH = compact ? 0 : mainPx + HudScalePx(7, sc);
	auto fieldWidth = [&](const wchar_t* label, const wchar_t* value) {
		return SurfTextWFont(font, label) + gap + SurfTextWFont(font, value);
	};
	int leftWidth = 0, rightWidth = 0, singleWidth = 0;
	for (int line = 0; line < lines; ++line) {
		const MemoryHudRow& first = rows[left[line]];
		const int width = fieldWidth(first.label, first.value);
		const MemoryHudRow* second = right[line] >= 0 ? &rows[right[line]] : nullptr;
		const wchar_t* secondLabel = second ? second->label : first.secondLabel;
		const wchar_t* secondValue = second ? second->value : first.secondValue;
		if (secondLabel) {
			const int other = fieldWidth(secondLabel, secondValue);
			if (width > leftWidth) leftWidth = width;
			if (other > rightWidth) rightWidth = other;
		} else if (width > singleWidth) singleWidth = width;
	}
	const int pairWidth = leftWidth + pairGap + rightWidth;
	const int inner = pairWidth > singleWidth ? pairWidth : singleWidth;
	const int panelW = pad * 2 + inner;
	const int panelH = pad * 2 + titleH + rowH * lines;
	int x = 0, y = 0;
	HudFinalizePos(&g_memoryHudAbs, &g_memoryHudOffX, &g_memoryHudOffY,
		g_memoryHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = compact ? RGB(65, 225, 178) : RGB(104, 204, 236);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudSideAccent(x, y, panelH, accent, HudScalePx(3, sc));
	HudCornerBrackets(x, y, panelW, panelH, HudScalePx(10, sc), accent, preview ? 210 : 120);
	int ty = y + pad;
	if (!compact) {
		const COLORREF rail[3] = { rows[0].base, rows[detailed ? 2 : 1].base, rows[detailed ? 5 : 2].base };
		for (int i = 0; i < 3; ++i) {
			SurfColor(GetRValue(rail[i]), GetGValue(rail[i]), GetBValue(rail[i]), 235);
			SurfFill(x + panelW * i / 3, y, x + panelW * (i + 1) / 3, y + HudScalePx(2, sc));
		}
		SurfTextAt(font, x + pad, ty, RGB(184, 222, 232), UiText(UiId::MemoryHudCardTitle, L"MEMORY"));
		const wchar_t* tag = UiText(UiId::MemoryHudBrand, L"Skeeto");
		const int tagPad = HudScalePx(4, sc);
		const int tagW = SurfTextWFont(font, tag) + tagPad * 2;
		const int tagX = x + panelW - pad - tagW;
		SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), 34);
		SurfFill(tagX, ty - 1, x + panelW - pad, ty + mainPx + HudScalePx(2, sc));
		SurfTextAt(font, tagX + tagPad, ty, RGB(132, 205, 224), tag);
		ty += titleH;
	}
	for (int line = 0; line < lines; ++line) {
		int tx = x + pad;
		if (!compact) {
			const COLORREF base = rows[left[line]].base;
			SurfColor(GetRValue(base), GetGValue(base), GetBValue(base), 15);
			SurfFill(tx - 2, ty, x + panelW - pad + 2, ty + rowH);
		}
		auto field = [&](int at, const wchar_t* label, const wchar_t* value,
			COLORREF base, COLORREF color, bool single) {
			SurfTextAt(font, at, ty, compact ? color : base, label);
			const int valueX = single ? x + panelW - pad - SurfTextWFont(font, value)
				: at + SurfTextWFont(font, label) + gap;
			SurfTextAt(font, valueX, ty, color, value);
		};
		const MemoryHudRow& first = rows[left[line]];
		const MemoryHudRow* second = right[line] >= 0 ? &rows[right[line]] : nullptr;
		const wchar_t* secondLabel = second ? second->label : first.secondLabel;
		const wchar_t* secondValue = second ? second->value : first.secondValue;
		field(tx, first.label, first.value, first.base, first.color, !secondLabel);
		if (secondLabel) {
			const int secondX = x + panelW - pad - fieldWidth(secondLabel, secondValue);
			field(secondX, secondLabel, secondValue,
				second ? second->base : first.base, second ? second->color : first.color, false);
		}
		ty += rowH;
	}
}

static bool MemoryHudPaintTexture(int sw, int sh, bool preview) {
	using namespace instrument;
	const int sc = HudClampScale(g_memoryHudScale);
	const int fontPx = HudScalePx(g_memoryHudLayoutFont, sc);
	const int detailPx = HudScalePx(HudSmLayoutBase(g_memoryHudLayoutFont), sc);
	const auto font = HudAcquireLayoutFont(fontPx, memoryHudFontSlot, 700);
	const auto detail = HudAcquireLayoutFont(detailPx, memoryHudDetailFontSlot, 600);
	if (!font || !detail) return false;

	MemoryHudRow rows[7]{};
	const bool full = MemoryHudBuildRows(rows, preview) == 7;
	struct Cell {
		Area area;
		const wchar_t *label, *value;
		unsigned long font;
		int height, valueWidth;
		COLORREF color;
	};
	Cell cells[9]{};
	int count = 0;
	Size size{HudScalePx(full ? 360 : 288, sc), HudScalePx(full ? 158 : 79, sc)};
	auto add = [&](int row, int column, const wchar_t* label, const wchar_t* value, COLORREF color) {
		const Area area = MemoryMetric(full, row, column);
		const auto f = row == 0 ? font : detail;
		const int h = row == 0 ? fontPx : detailPx;
		const int valueWidth = SurfTextWFont(f, value);
		size = Fit(size, area, SurfTextWFont(f, label) + HudScalePx(7, sc) + valueWidth, h);
		cells[count++] = {area, label, value, f, h, valueWidth, color};
	};
	auto metric = [&](int row, int column, int i) {
		const auto& m = rows[i];
		const bool alert = m.color == RGB(255, 86, 72) || m.color == RGB(248, 194, 88);
		const COLORREF color = alert ? m.color : (row < 2 ? RGB(245, 247, 249) : RGB(212, 218, 224));
		add(row, column, m.label, m.value, color);
	};

	// Remaining address space is the primary readout; cache and entity count are secondary.
	metric(0, 0, full ? 2 : 1);
	metric(1, 1, 0);
	metric(1, 2, full ? 5 : 2);
	if (full) {
		const COLORREF quiet = RGB(212, 218, 224);
		metric(2, 1, 1);
		add(2, 2, rows[1].secondLabel, rows[1].secondValue, quiet);
		metric(3, 0, 3);
		metric(4, 1, 4);
		add(4, 2, rows[4].secondLabel, rows[4].secondValue, quiet);
		metric(5, 0, 6);
	}

	const int material = ResolvePlate(Memory, size, sw, sh);
	if (material < 0) return false;
	int x = 0, y = 0;
	HudFinalizePos(&g_memoryHudAbs, &g_memoryHudOffX, &g_memoryHudOffY,
		g_memoryHudAlign, sw, sh, size.w, size.h, &x, &y);
	// Keep only the copper manifold from the art; the diagnostics share one uninterrupted shelf.
	if (!DrawPlatePart(Memory, material, x, y, size, {0,0,19,100}, {0,0,92,194})) return false;
	FillPlateArea(x, y, size, {19,4,98,97}, 24, 20, 18, 108);
	FillPlateArea(x, y, size, {19,3,98,5}, 181, 124, 82, 150);
	FillPlateArea(x, y, size, {19,97,98,99}, 90, 74, 64, 120);
	if (full) FillPlateArea(x, y, size, {22,38,96,39}, 174, 131, 94, 110);

	for (int i = 0; i < count; ++i) {
		const auto& c = cells[i];
		const int textY = CenterY(y, size, c.area, c.height);
		const COLORREF labelColor = i == 0 ? RGB(227, 185, 139) : RGB(177, 184, 191);
		SurfTextAt(c.font, x + Px(size.w, c.area.left), textY, labelColor, c.label);
		SurfTextAt(c.font, x + Px(size.w, c.area.right) - c.valueWidth, textY, c.color, c.value);
	}
	return true;
}

void MemoryHudPaint() {
	const bool preview = HudMenuPage(kMenuPageMemoryHud);
	if (!HudWantsDraw(g_optMemoryHud, kMenuPageMemoryHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || !MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	if (g_memoryHudTexture && MemoryHudPaintTexture(sw, sh, preview)) return;
	MemoryHudPaintLayout(sw, sh, preview, g_memoryHudStyle != 0);
}

void MemoryHudResetRuntime() {
	g_memoryClearDcPending.store(false, std::memory_order_release);
	g_memoryClearDcManual.store(false, std::memory_order_release);
	MemoryHudClearSample();
}

int MemoryHudBridgeState() {
	return g_memoryBridgeState;
}

void MemoryHudCancelAutoClearPending() {
	g_memoryClearDcPending.store(false, std::memory_order_release);
}

void MemoryHudRequestManualClear() {
	g_memoryClearDcManual.store(true, std::memory_order_release);
}

void MemoryHudBumpSample() {
	g_memoryHudSampleAt = 0;
}

int MemoryHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kMemoryHudMenuItems));
}

bool MemoryHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageMemoryHud) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const MemoryHudMenuItem* item = SinglePageMenuItemAt(kMemoryHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case MemoryHudMenuAction::Toggle:
		g_optMemoryHud = !g_optMemoryHud;
		MemoryHudBumpSample();
		if (!g_optMemoryHud && !SignalEnabled(SigMemory) && !g_optClientAutoClearDatacache) MemoryHudClearSample();
		break;
	case MemoryHudMenuAction::AdjustScale:
		g_memoryHudScale = MenuHudScaleCycle(g_memoryHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_memoryHudScale = HudClampScale(g_memoryHudScale);
		break;
	case MemoryHudMenuAction::ResetPosition:
		g_memoryHudAlign = 0;
		g_memoryHudAbs = false;
		g_memoryHudOffX = 24;
		g_memoryHudOffY = 168;
		break;
	case MemoryHudMenuAction::ToggleTexture:
		g_memoryHudTexture = !g_memoryHudTexture;
		break;
	case MemoryHudMenuAction::CycleStyle:
		g_memoryHudStyle = g_memoryHudStyle ? 0 : 1;
		break;
	case MemoryHudMenuAction::CycleInfo:
		g_memoryHudInfo = g_memoryHudInfo ? 0 : 1;
		MemoryHudBumpSample();
		if (!g_memoryHudInfo) MemoryHudSetScanWanted(false);
		break;
	default:
		return false;
	}
	ClampMemoryHud();
	SaveSettings();
	Log("menu: memoryHud=%d style=%d ox=%d oy=%d font=%d scale=%d bridge=%d",
		g_optMemoryHud ? 1 : 0, g_memoryHudStyle, g_memoryHudOffX, g_memoryHudOffY,
		g_memoryHudFont, g_memoryHudScale, MemoryHudBridgeState());
	EngClientCmd("play buttons/button14");
	return true;
}

bool MemoryHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageMemoryHud) return false;
	if (MenuFontAdjustHeld()) {
		g_memoryHudFont = ClampAdd(g_memoryHudFont, dir * kHudFontStep, kHudFontMin, kHudFontMax);
		g_memoryHudLayoutFont = g_memoryHudFont;
		MemoryHudInvalidateFont();
		SaveSettings();
	} else {
		g_memoryHudScale = ClampAdd(g_memoryHudScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_memoryHudScale = HudClampScale(g_memoryHudScale);
		SaveSettings();
	}
	return true;
}
