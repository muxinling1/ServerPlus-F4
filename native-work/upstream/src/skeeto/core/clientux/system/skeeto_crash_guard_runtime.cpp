#include "clientux/system/skeeto_crash_guard_runtime.h"
#include "platform/skeeto_cache_offload.h"
#include "shared/skeeto_ui_text.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "shared/skeeto_fcvar_bits.h"
#include "clientux/system/skeeto_local_play.h"
#include "clientux/system/skeeto_crash_guard_bus_externs.h"
#include "hud/satellite/skeeto_memory_hud.h"
#include "hud/satellite/skeeto_cache_offload_hud.h"
#include "bus/helpers/skeeto_memread.h"
#include "view/skeeto_viewmodel_runtime.h"
#include <cstring>
#include <cstdio>

struct CrashGuardPatch {
	void* address;
	unsigned char before[8], after[8];
	size_t length;
	DWORD protection;
	bool writable;
};
struct CrashGuardCommitResult { bool committed; bool protectionWarning; };
static bool CrashGuardReadable(const void* address, size_t length) {
	if (!address || !length) return false;
	MEMORY_BASIC_INFORMATION info{};
	if (!skmem::Query(address, &info, (uintptr_t)_ReturnAddress()) || info.State != MEM_COMMIT
		|| (info.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
	const uintptr_t start = reinterpret_cast<uintptr_t>(address);
	const uintptr_t region = reinterpret_cast<uintptr_t>(info.BaseAddress);
	return start >= region && start - region <= info.RegionSize
		&& length <= info.RegionSize - (start - region);
}
static void CrashGuardChange(CrashGuardPatch& change, void* address, unsigned before, unsigned after, size_t length) {
	change = {};
	change.address = address;
	change.length = length <= sizeof(unsigned) ? length : 0;
	memcpy(change.before, &before, change.length);
	memcpy(change.after, &after, change.length);
}
static CrashGuardCommitResult CrashGuardCommit(CrashGuardPatch* changes, int count) {
	if (!changes || count < 1 || count > 12) return {};
	bool ok = false;
	bool protectionsRestored = true;
	int written = 0;
	__try {
		for (int i = 0; i < count; ++i) {
			auto& c = changes[i];
			c.writable = false;
			if (!c.length || c.length > sizeof(c.before) || !CrashGuardReadable(c.address, c.length)
				|| memcmp(c.address, c.before, c.length)) return {};
		}
		bool protectedAll = true;
		for (int i = 0; i < count; ++i) {
			auto& c = changes[i];
			if (!memcmp(c.before, c.after, c.length)) continue;
			if (!VirtualProtect(c.address, c.length, PAGE_EXECUTE_READWRITE, &c.protection)) {
				protectedAll = false; break;
			}
			c.writable = true;
		}
		if (protectedAll) {
			for (int i = 0; i < count; ++i)
				if (memcmp(changes[i].address, changes[i].before, changes[i].length)) protectedAll = false;
		}
		if (protectedAll) {
			for (int i = 0; i < count; ++i) {
				if (changes[i].writable) memcpy(changes[i].address, changes[i].after, changes[i].length);
				written = i + 1;
			}
			ok = true;
		}
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		for (int i = written - 1; i >= 0; --i) {
			auto& c = changes[i];
			if (c.writable && CrashGuardReadable(c.address, c.length)
				&& !memcmp(c.address, c.after, c.length)) memcpy(c.address, c.before, c.length);
		}
	}
	// Reverse order also restores the original protection when several changes share a page.
	SYSTEM_INFO systemInfo{};
	GetSystemInfo(&systemInfo);
	const uintptr_t pageSize = systemInfo.dwPageSize ? systemInfo.dwPageSize : 4096u;
	const uintptr_t pageMask = ~(pageSize - 1u);
	for (int i = count - 1; i >= 0; --i) {
		auto& c = changes[i];
		if (!c.writable) continue;
		const uintptr_t page = reinterpret_cast<uintptr_t>(c.address) & pageMask;
		bool hasEarlierChangeOnPage = false;
		for (int j = 0; j < i; ++j) {
			if (changes[j].writable && (reinterpret_cast<uintptr_t>(changes[j].address) & pageMask) == page) {
				hasEarlierChangeOnPage = true;
				break;
			}
		}
		if (hasEarlierChangeOnPage) { c.writable = false; continue; }
		FlushInstructionCache(GetCurrentProcess(), c.address, c.length);
		DWORD unused = 0;
		if (!VirtualProtect(c.address, c.length, c.protection, &unused)
			&& !VirtualProtect(c.address, c.length, c.protection, &unused)) protectionsRestored = false;
		for (int j = 0; j < count; ++j)
			if ((reinterpret_cast<uintptr_t>(changes[j].address) & pageMask) == page) changes[j].writable = false;
	}
	return {ok, !protectionsRestored};
}
static int CrashGuardNormalize(int value, bool cache) {
	if (cache) return value == 512 || value == 1024 || value == 2048 ? value : 0;
	return value == 32768 || value == 65535 || value == 131072 ? value : 0;
}
enum CrashGuardState {
	kCrashGuardNoChange, kCrashGuardPending, kCrashGuardArmed, kCrashGuardApplied,
	kCrashGuardUnsupported, kCrashGuardConflict, kCrashGuardLate, kCrashGuardFailed
};
std::atomic<int> g_crashGuardCacheState{kCrashGuardNoChange}, g_crashGuardIndexState{kCrashGuardNoChange};
std::atomic_bool g_crashGuardCacheProtectionWarning{false}, g_crashGuardIndexProtectionWarning{false};
static int g_crashGuardLaunchCacheMb = 0, g_crashGuardLaunchIndexCount = 0;
static DWORD g_crashGuardStartedAt = 0, g_crashGuardCacheTryAt = 0;
static std::atomic_bool g_crashGuardStatusRequested{false};
static HMODULE g_crashGuardShader = nullptr;
using CrashGuardIndexInitFn = void(__thiscall*)(void*);
static CrashGuardIndexInitFn g_crashGuardIndexInit = nullptr;
static CrashGuardPatch g_crashGuardIndexEntry{};
static std::atomic_bool g_crashGuardIndexEntryOwned{false};
static bool CrashGuardModule(HMODULE module, DWORD timestamp, DWORD imageSize) {
	if (!CrashGuardReadable(module, sizeof(IMAGE_DOS_HEADER))) return false;
	__try {
		const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
		if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 4096) return false;
		const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const unsigned char*>(module) + dos->e_lfanew);
		return CrashGuardReadable(nt, sizeof(*nt)) && nt->Signature == IMAGE_NT_SIGNATURE
			&& nt->FileHeader.Machine == IMAGE_FILE_MACHINE_I386
			&& nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC
			&& nt->FileHeader.TimeDateStamp == timestamp && nt->OptionalHeader.SizeOfImage == imageSize;
	} __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static int CrashGuardShaderDelta(HMODULE module) {
	if (CrashGuardModule(module, 0x6A440E0A, 0xFF000)) return 0;
	if (CrashGuardModule(module, 0x6A440DF3, 0xFF000)) return -32;
	return 1; // Unsupported; never treat a failed check as the DX9 offsets.
}
static bool CrashGuardBytes(const void* address, const unsigned char* bytes, size_t length) {
	return CrashGuardReadable(address, length) && memcmp(address, bytes, length) == 0;
}
static bool CrashGuardIndexLayout(HMODULE module, int delta) {
	if (delta == 1) return false;
	auto* base = reinterpret_cast<unsigned char*>(module);
	static const unsigned char ctor[] = {0x53,0x56,0x8B,0xF1,0x57,0x8D,0x4E,0x04,0xC7,0x06};
	static const unsigned char call[] = {0x0F,0xB6,0xC0,0x50,0x68};
	static const unsigned char count[] = {0xC7,0x86,0xC8,0x03,0,0};
	static const unsigned char bytes[] = {0xC7,0x86,0xCC,0x03,0,0};
	return CrashGuardBytes(base + 0xD9F0 + delta, ctor, sizeof(ctor))
		&& CrashGuardBytes(base + 0xCCD1 + delta, call, sizeof(call))
		&& CrashGuardBytes(base + 0xDB24 + delta, count, sizeof(count))
		&& CrashGuardBytes(base + 0xDB1A + delta, bytes, sizeof(bytes))
		&& base[0x8D70 + delta] == 0xB8 && base[0x8D75 + delta] == 0xC3
		&& *reinterpret_cast<uintptr_t*>(base + 0xCE488) == *reinterpret_cast<uintptr_t*>(base + 0xD9FA + delta);
}
void CrashGuardRestoreIndexEntry() {
	if (!g_crashGuardIndexEntryOwned.load(std::memory_order_acquire)) return;
	CrashGuardPatch restore = g_crashGuardIndexEntry;
	memcpy(restore.before, g_crashGuardIndexEntry.after, restore.length);
	memcpy(restore.after, g_crashGuardIndexEntry.before, restore.length);
	const auto result = CrashGuardCommit(&restore, 1);
	if (result.protectionWarning) g_crashGuardIndexProtectionWarning.store(true, std::memory_order_release);
	if (result.committed) g_crashGuardIndexEntryOwned.store(false, std::memory_order_release);
}
static void __fastcall CrashGuardIndexInitHook(void* object, void*) {
	// Runs in the game's native renderer initialization, before original Init allocates buffers.
	// CAS handles device-reset/reentrant calls even if restoring the prologue is refused.
	int armed = kCrashGuardArmed;
	if (g_crashGuardIndexState.compare_exchange_strong(armed, kCrashGuardPending, std::memory_order_acq_rel)) {
		int state = kCrashGuardConflict;
		__try {
			auto* base = reinterpret_cast<unsigned char*>(g_crashGuardShader);
			const int d = CrashGuardShaderDelta(g_crashGuardShader);
			if (CrashGuardIndexLayout(g_crashGuardShader, d) && object == base + 0xCE488) {
				auto* mesh = static_cast<unsigned char*>(object);
				if (*reinterpret_cast<void**>(mesh + 0x1EC) || *reinterpret_cast<void**>(mesh + 0x3C0)
					|| *reinterpret_cast<void**>(mesh + 0x3C4)) state = kCrashGuardLate;
				else {
					const unsigned count = (static_cast<unsigned>(g_crashGuardLaunchIndexCount) + 1u) & ~1u;
					CrashGuardPatch changes[6]{};
					CrashGuardChange(changes[0], base + 0x8D71 + d, 32768, count, 4);
					CrashGuardChange(changes[1], base + 0xCCD6 + d, 32768, count, 4);
					CrashGuardChange(changes[2], base + 0xDB2A + d, 32768, count, 4);
					CrashGuardChange(changes[3], base + 0xDB20 + d, 65536, count * 2u, 4);
					// The embedded object was already constructed by the DLL's CRT; no GPU/CPU buffer exists yet.
					CrashGuardChange(changes[4], mesh + 0x3C8, 32768, count, 4);
					CrashGuardChange(changes[5], mesh + 0x3CC, 65536, count * 2u, 4);
					const auto result = CrashGuardCommit(changes, 6);
					if (result.protectionWarning) g_crashGuardIndexProtectionWarning.store(true, std::memory_order_release);
					state = result.committed ? kCrashGuardApplied : kCrashGuardFailed;
				}
			}
		} __except (EXCEPTION_EXECUTE_HANDLER) { state = kCrashGuardFailed; }
		g_crashGuardIndexState.store(state, std::memory_order_release);
	}
	CrashGuardRestoreIndexEntry();
	if (g_crashGuardIndexInit) g_crashGuardIndexInit(object);
}
void CrashGuardBootstrap() {
	g_crashGuardLaunchCacheMb = g_optCrashGuardCacheMb;
	g_crashGuardLaunchIndexCount = g_optCrashGuardIndexCount;
	g_crashGuardStartedAt = GetTickCount();
	if (g_crashGuardLaunchCacheMb) g_crashGuardCacheState.store(kCrashGuardPending, std::memory_order_release);
	if (!g_crashGuardLaunchIndexCount) return; // No loading, scanning, patching or Hook at "No change".
	g_crashGuardIndexState.store(kCrashGuardUnsupported, std::memory_order_release);
	const char* name = CmdLineHasFlag("-vulkan") ? "shaderapivk.dll" : "shaderapidx9.dll";
	g_crashGuardShader = GetModuleHandleA(name);
	// Never load a renderer on this worker: CShaderDeviceBase's CRT constructor records
	// the loading thread as device owner. Preloading here makes native main-thread events
	// requeue indefinitely (confirmed in the two 2026-10-07 startup OOM dumps).
	// Wait only for the game's normal loader. No Source interfaces, extra thread or IO.
	const DWORD waitStarted = GetTickCount();
	while (!g_crashGuardShader && g_run.load(std::memory_order_relaxed)
		&& GetTickCount() - waitStarted < 15000u) {
		Sleep(1);
		g_crashGuardShader = GetModuleHandleA(name);
	}
	Log("crashguard: native backend=%s module=%p wait=%lu ms worker=%lu requested=%d",
		name, g_crashGuardShader, GetTickCount() - waitStarted, GetCurrentThreadId(), g_crashGuardLaunchIndexCount);
	const int d = CrashGuardShaderDelta(g_crashGuardShader);
	if (d == 1) return;
	g_crashGuardIndexState.store(kCrashGuardConflict, std::memory_order_release);
	__try {
		auto* base = reinterpret_cast<unsigned char*>(g_crashGuardShader);
		auto* mesh = base + 0xCE488;
		// GetModuleHandle may see the image before its CRT has constructed CMeshMgr.
		// A zero vtable is still loading, not evidence of another platform's patch.
		// Wait for the original constructor; never patch a half-constructed instance.
		while (!*reinterpret_cast<volatile uintptr_t*>(mesh) && g_run.load(std::memory_order_relaxed)
			&& GetTickCount() - waitStarted < 15000u) Sleep(1);
		if (!CrashGuardIndexLayout(g_crashGuardShader, d)) {
			Log("crashguard: index layout refused live-vtable=%p ctor-vtable=%p wait=%lu ms",
				*reinterpret_cast<void**>(mesh), *reinterpret_cast<void**>(base + 0xD9FA + d), GetTickCount() - waitStarted);
			return;
		}
		if (*reinterpret_cast<void**>(mesh + 0x1EC) || *reinterpret_cast<void**>(mesh + 0x3C0)
			|| *reinterpret_cast<void**>(mesh + 0x3C4)) {
			g_crashGuardIndexState.store(kCrashGuardLate, std::memory_order_release); return;
		}
		static const unsigned char prologue[] = {0x56,0x8B,0xF1,0x57,0x6A,0x24};
		auto* entry = base + 0xCC90 + d;
		if (!CrashGuardBytes(entry, prologue, sizeof(prologue))) {
			Log("crashguard: index Init entry differs from original; skip"); return;
		}
		auto* trampoline = static_cast<unsigned char*>(VirtualAlloc(nullptr, 11, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
		if (!trampoline) { g_crashGuardIndexState.store(kCrashGuardFailed, std::memory_order_release); return; }
		memcpy(trampoline, prologue, 6);
		trampoline[6] = 0xE9;
		const uintptr_t returnJump = reinterpret_cast<uintptr_t>(entry + 6) - reinterpret_cast<uintptr_t>(trampoline + 11);
		memcpy(trampoline + 7, &returnJump, 4);
		DWORD previous = 0;
		if (!VirtualProtect(trampoline, 11, PAGE_EXECUTE_READ, &previous)) {
			VirtualFree(trampoline, 0, MEM_RELEASE);
			g_crashGuardIndexState.store(kCrashGuardFailed, std::memory_order_release); return;
		}
		FlushInstructionCache(GetCurrentProcess(), trampoline, 11);
		g_crashGuardIndexInit = reinterpret_cast<CrashGuardIndexInitFn>(trampoline);
		g_crashGuardIndexEntry = {};
		g_crashGuardIndexEntry.address = entry;
		g_crashGuardIndexEntry.length = 6;
		memcpy(g_crashGuardIndexEntry.before, prologue, 6);
		g_crashGuardIndexEntry.after[0] = 0xE9;
		const uintptr_t detourJump = reinterpret_cast<uintptr_t>(&CrashGuardIndexInitHook) - reinterpret_cast<uintptr_t>(entry + 5);
		memcpy(g_crashGuardIndexEntry.after + 1, &detourJump, 4);
		g_crashGuardIndexEntry.after[5] = 0x90;
		g_crashGuardIndexEntryOwned.store(true, std::memory_order_release);
		g_crashGuardIndexState.store(kCrashGuardArmed, std::memory_order_release);
		CrashGuardPatch install = g_crashGuardIndexEntry; // Keep the published entry bytes immutable for the native caller.
		const auto installResult = CrashGuardCommit(&install, 1);
		if (installResult.protectionWarning) g_crashGuardIndexProtectionWarning.store(true, std::memory_order_release);
		if (!installResult.committed) {
			// A protection-restore failure may still have installed our bytes; retain the valid trampoline.
			CrashGuardRestoreIndexEntry();
			g_crashGuardIndexState.store(kCrashGuardFailed, std::memory_order_release);
		}
	} __except (EXCEPTION_EXECUTE_HANDLER) { g_crashGuardIndexState.store(kCrashGuardFailed, std::memory_order_release); }
	Log("crashguard: index startup state=%d", g_crashGuardIndexState.load(std::memory_order_acquire));
}
static int CrashGuardApplyCache() {
	if (!g_cvar) return kCrashGuardPending;
	const HMODULE module = GetModuleHandleA("datacache.dll");
	if (!module) return kCrashGuardPending;
	if (!CrashGuardModule(module, 0x6A440DAD, 0x49000)) return kCrashGuardUnsupported;
	unsigned used = 0, limit = 0;
	if (!MemoryHudReadDc(&used, &limit)) return kCrashGuardPending;
	__try {
		auto* base = reinterpret_cast<unsigned char*>(module);
		void* root = CvarParent(CvarFind("datacachesize"));
		static const unsigned char arithmetic[] = {0x99,0x81,0xE2,0xFF,0xFF,0x0F,0,0x03,0xC2,0xC1,0xF8,0x14};
		static const unsigned char setter[] = {0x55,0x8B,0xEC,0x56,0x57,0x8B,0x7D,0x08,0x8D,0x71,0x08};
		static const unsigned char callback[] = {0x55,0x8B,0xEC,0x83,0xEC,0x08,0x8B,0x45,0x08,0x50,0x8D,0x4D,0xF8};
		if (root != base + 0x3D858 || !CrashGuardReadable(root, 0x48)
			|| *reinterpret_cast<void**>(base + 0x3D89C) != base + 0x18E0
			|| !CrashGuardBytes(base + 0x1402, arithmetic, sizeof(arithmetic))
			|| !CrashGuardBytes(base + 0x1924, arithmetic, sizeof(arithmetic))
			|| !CrashGuardBytes(base + 0x13E0, setter, sizeof(setter))
			|| !CrashGuardBytes(base + 0x18E0, callback, sizeof(callback))) return kCrashGuardConflict;
		void* cache = GetIface("datacache.dll", "VDataCache003");
		if (!IfaceAlive(cache) || VGet(cache, 5) != base + 0x13E0) return kCrashGuardConflict;
		CrashGuardPatch changes[4]{};
		const float wanted = static_cast<float>(g_crashGuardLaunchCacheMb);
		unsigned newMax = 0; memcpy(&newMax, &wanted, 4);
		CrashGuardChange(changes[0], base + 0x2A7FC, 0x44000000u, newMax, 4); // 512.0f
		CrashGuardChange(changes[1], base + 0x3D898, 0x44000000u, newMax, 4); // ConVar maximum
		const unsigned shift = g_crashGuardLaunchCacheMb == 2048 ? 0xE8u : 0xF8u;
		// Preserve native rounding and -1 sentinel; use logical SHR for unsigned 2GiB budgets.
		CrashGuardChange(changes[2], base + 0x140C, 0xF8, shift, 1);
		CrashGuardChange(changes[3], base + 0x192E, 0xF8, shift, 1);
		const auto result = CrashGuardCommit(changes, 4);
		if (result.protectionWarning) g_crashGuardCacheProtectionWarning.store(true, std::memory_order_release);
		if (!result.committed) return kCrashGuardFailed;
		const unsigned bytes = static_cast<unsigned>(g_crashGuardLaunchCacheMb) << 20;
		int signedBytes = 0; memcpy(&signedBytes, &bytes, sizeof(bytes));
		using SetSizeFn = void(__thiscall*)(void*, int);
		reinterpret_cast<SetSizeFn>(base + 0x13E0)(cache, signedBytes);
		// Native SetSize also updates the ConVar string/value via its own callback, once.
		return MemoryHudReadDc(&used, &limit) && limit == bytes
			&& *reinterpret_cast<int*>(base + 0x3D888) == g_crashGuardLaunchCacheMb
			? kCrashGuardApplied : kCrashGuardFailed;
	} __except (EXCEPTION_EXECUTE_HANDLER) { return kCrashGuardFailed; }
}
static const wchar_t* CrashGuardStateName(int state) {
	switch (state) {
	case kCrashGuardNoChange: return UiText(UiId::CrashGuardNoChange, L"不改");
	case kCrashGuardPending: return UiText(UiId::CrashGuardPending, L"等待启动应用");
	case kCrashGuardArmed: return UiText(UiId::CrashGuardArmed, L"等待原生初始化");
	case kCrashGuardApplied: return UiText(UiId::CrashGuardApplied, L"已应用");
	case kCrashGuardUnsupported: return UiText(UiId::CrashGuardUnsupported, L"游戏 DLL 版本不匹配，未修改");
	case kCrashGuardConflict: return UiText(UiId::CrashGuardConflict, L"原始状态不匹配，已跳过");
	case kCrashGuardLate: return UiText(UiId::CrashGuardLate, L"缓冲区已初始化，已跳过");
	default: return UiText(UiId::CrashGuardFailed, L"应用或核验失败");
	}
}

static void CrashGuardFormatState(int state, bool protectionWarning, wchar_t* output, size_t capacity);
static const wchar_t* CacheOffloadStateName(skeeto_cache::Status status);
void CrashGuardMenuFormatState(int state, bool protectionWarning, wchar_t* output, size_t capacity) {
	CrashGuardFormatState(state, protectionWarning, output, capacity);
}
bool LocalListenMenuTeleportBug() { return LocalBugTeleport(); }
void LocalListenMenuPickCharacter(int digit) { LocalPlayMenuPickCharacter(digit); }
void LocalListenMenuSetCharChange(bool enabled) { LocalPlaySetCharChangeEnabled(enabled, "char-menu"); }
const char* ParrySoundMenuDisplayName() { return ParrySoundDisplayName(); }
const wchar_t* CacheOffloadMenuStateName(skeeto_cache::Status status) { return CacheOffloadStateName(status); }
static void CrashGuardFormatState(int state, bool protectionWarning, wchar_t* output, size_t capacity) {
	const wchar_t* name = CrashGuardStateName(state);
	if (protectionWarning)
		swprintf_s(output, capacity, UiText(UiId::CrashGuardProtectionWarningFormat,
			L"%s（恢复内存页原权限失败，请检查并重启游戏）"), name);
	else wcscpy_s(output, capacity, name);
}
static void CrashGuardEcho(const wchar_t* text) {
	char utf8[1536]{};
	if (WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8), nullptr, nullptr)) ConEcho(utf8);
}
static const wchar_t* CacheOffloadStateName(skeeto_cache::Status status) {
	switch(status) {
	case skeeto_cache::Status::Off: return UiText(UiId::CacheOffloadOff,L"未启用");
	case skeeto_cache::Status::Starting: return UiText(UiId::CacheOffloadStarting,L"等待缓存接口");
	case skeeto_cache::Status::Ready: return UiText(UiId::CacheOffloadReady,L"已启用");
	case skeeto_cache::Status::Unsupported: return UiText(UiId::CacheOffloadUnsupported,L"游戏 DLL 版本不匹配，未启用");
	case skeeto_cache::Status::Conflict: return UiText(UiId::CacheOffloadConflict,L"检测到缓存接口改动，已停止搬运");
	case skeeto_cache::Status::HostFailed: return UiText(UiId::CacheOffloadHostFailed,L"辅助进程不可用，已停止搬运");
	default: return UiText(UiId::CacheOffloadFailed,L"初始化失败，未启用");
	}
}
static void CacheOffloadReport() {
	const auto s=skeeto_cache::ReadSnapshot();
	wchar_t text[384]{};
	swprintf_s(text,UiText(UiId::CacheOffloadReportLaunch,L"缓存搬运: 保存=%d, 本次启动=%d, 状态=%s"),
		g_optCacheOffload?1:0,g_cacheOffloadLaunch?1:0,CacheOffloadStateName(s.status));
	CrashGuardEcho(text);
	swprintf_s(text,UiText(UiId::CacheOffloadReportBytes,L"当前外置=%u 项 / %.2f MB; 模型=%.2f MB, 动画=%.2f MB, 声音=%.2f MB"),
		s.coldItems,(s.meshBytes+s.animationBytes+s.audioBytes)/1048576.0,s.meshBytes/1048576.0,s.animationBytes/1048576.0,s.audioBytes/1048576.0);
	CrashGuardEcho(text);
	swprintf_s(text,UiText(UiId::CacheOffloadReportHost,L"辅助进程 PID=%u, 实际映射=%.1f MB, 正在搬运=%u 项 / %.1f MB"),s.hostPid,s.hostBytes/1048576.0,s.pendingItems,s.pendingBytes/1048576.0);
	CrashGuardEcho(text);
	swprintf_s(text,UiText(UiId::CacheOffloadReportCounts,L"取回=%u 次, 失败=%u 次, 保护不足保留=%u 项, 累计回收=%.2f MB"),s.restores,s.failures,s.unsafeItems,s.reclaimedBytes/1048576.0);
	CrashGuardEcho(text);
	swprintf_s(text,UiText(UiId::CacheOffloadReportHistory,L"本次启动: 累计搬出=%.2f MB / %u 次, 外置峰值=%.2f MB"),s.movedBytes/1048576.0,s.moves,s.peakColdBytes/1048576.0);
	CrashGuardEcho(text);
	const wchar_t* names[3]{UiText(UiId::CacheOffloadModel,L"模型"),UiText(UiId::CacheOffloadAnimation,L"动画"),UiText(UiId::CacheOffloadSound,L"声音")};
	for(int i=0;i<3;++i){
		swprintf_s(text,UiText(UiId::CacheOffloadReportSource,L"%s: 接入=%d, 源缓存=%.2f MB, 锁定采样=%.2f MB / %u 项, 跟踪=%u 项, 保护不足保留=%u 项"),
			names[i],(s.boundMask&(1u<<i))?1:0,s.residentBytes[i]/1048576.0,s.lockedBytes[i]/1048576.0,s.lockedItems[i],s.trackedItems[i],s.unsafePerKind[i]);
		CrashGuardEcho(text);
		swprintf_s(text,UiText(UiId::CacheOffloadReportRetained,L"%s: 近期访问=%.2f MB, 保护不足保留=%.2f MB, 旧动画池=%.2f MB; 原生锁定累计字段=%u 字节 / %u 项"),
			names[i],s.idleBytes[i]/1048576.0,s.unsafeBytes[i]/1048576.0,s.slabBytes[i]/1048576.0,s.rawLockedBytes[i],s.rawLockedItems[i]);
		CrashGuardEcho(text);
	}
	swprintf_s(text,UiText(UiId::CacheOffloadReportAudio,L"声音 DLL 核验=%d, 声音接入=%d, 动画可释放页分配=%d; 当前闲置门槛=%u 秒，仅允许释放已核验的模型自身缓存锁"),
		s.audioVerified?1:0,(s.boundMask&(1u<<2))?1:0,s.independentAnimations?1:0,s.idleMs/1000u);
	CrashGuardEcho(text);
	CrashGuardEcho(UiText(UiId::CacheOffloadReportSchedule,L"搬运调度: 最多 16 项在途，每次维护总复制 512 KB、预算 0.5 ms（单次系统操作可能超出）；进图前 30 秒按闲置 3 秒挑选，之后恢复 10 秒。进图加速、在途搬运和主动回收逐 Paint 推进，其余巡检最多 20 Hz；辅助进程按事件唤醒。"));
	swprintf_s(text,UiText(UiId::CacheOffloadReportAudioHistory,L"声音 WaveData: 外置峰值=%.2f MB, 累计搬出=%.2f MB, 累计取回=%.2f MB, 状态查询=%u 次（外置时=%u 次）；只统计本分区，不代表全部声音内存。"),s.audioPeakBytes/1048576.0,s.audioMovedBytes/1048576.0,s.audioRestoredBytes/1048576.0,s.audioMetadataChecks,s.audioColdMetadataChecks);
	CrashGuardEcho(text);
	swprintf_s(text,UiText(UiId::CacheOffloadReportVa,L"独立缓冲占用 VA=%.2f MB, 搬出累计实际释放 VA=%.2f MB, 分配/释放失败=%u; 累计释放可重复，不是 AV 净增量，也不包含原生堆释放。"),
		s.bufferVaBytes/1048576.0,s.moveReleasedVaBytes/1048576.0,s.bufferFailures);
	CrashGuardEcho(text);
	swprintf_s(text,UiText(UiId::CacheOffloadReportMeshPin,L"模型自身缓存锁释放=%u 次, 帧结束提交=%u 次, 帧结束提交峰值=%.3f ms; 其他锁和裸指针仍保留。"),
		s.meshPinReleases,s.meshDeferredCommits,s.meshCommitPeakMs);
	CrashGuardEcho(text);
	swprintf_s(text,UiText(UiId::CacheOffloadReportInventory,L"锁定采样有效=%d, 巡检周期=%u ms（跨帧，不是 CPU 耗时）；逐条采样，非同时快照。保护不足含裸指针和接入前未知条目；保留原因可以重叠。"),s.inventoryReady?1:0,s.inventoryCycleMs);
	CrashGuardEcho(text);
	if(s.timing){
		swprintf_s(text,UiText(UiId::CacheOffloadReportTiming,L"HUD 计时: 最近窗口维护均值/峰值=%.3f/%.3f ms, 本次启动观测取回峰值=%.3f ms"),s.maintenanceAvgMs,s.maintenancePeakMs,s.restorePeakMs);
		CrashGuardEcho(text);
	}
	CrashGuardEcho(UiText(UiId::CacheOffloadTimingHint,L"维护计时只含本模块 Paint 工作；取回计时含映射、分配和复制，不含完整帧或其他 Hook/宿主开销。HUD 关闭或隐藏时停止计时。"));
	CrashGuardEcho(UiText(UiId::CacheOffloadMeasureHint,L"当前外置是此刻未取回的数据；VA释放累计只统计搬出时实际归还的独立页，允许重复，不等于 AV 净节省。回收是主动丢弃外置项，另行计数。其他锁、裸指针、旧动画池和不支持的资源仍留在游戏。"));
}
void CacheOffloadGamePump() {
	if(!g_run.load(std::memory_order_relaxed)||!g_ready.load(std::memory_order_acquire))return;
	if(g_cacheOffloadLaunch){
		const bool playing=EngInGame(),loading=EngDrawingLoading();
		skeeto_cache::SetTimingEnabled(g_optCacheOffload && g_optCacheOffloadHud && SkeetoFeaturesOn()
			&& !HudCustomHidden() && !g_hudPostMissionQuiet && playing && !loading
			&& !g_paintGameUiVisible.load(std::memory_order_relaxed));
		skeeto_cache::Pump(playing,loading);
	}
	if(g_cacheOffloadReportRequested.exchange(false,std::memory_order_acq_rel))CacheOffloadReport();
}
void SkCmd_CacheStatus(int*) { g_cacheOffloadReportRequested.store(true,std::memory_order_release); }
void SkCmd_CacheReclaim(int*) { if(g_cacheOffloadLaunch)skeeto_cache::RequestReclaim(); }
static void CrashGuardReport() {
	wchar_t line[384]{};
	wchar_t cacheState[160]{}, indexState[160]{};
	CrashGuardFormatState(g_crashGuardCacheState.load(std::memory_order_acquire),
		g_crashGuardCacheProtectionWarning.load(std::memory_order_acquire), cacheState, _countof(cacheState));
	CrashGuardFormatState(g_crashGuardIndexState.load(std::memory_order_acquire),
		g_crashGuardIndexProtectionWarning.load(std::memory_order_acquire), indexState, _countof(indexState));
	swprintf_s(line, UiText(UiId::CrashGuardReportCache, L"Datacache: 保存=%d MB, 本次启动=%d MB, 状态=%s (0=不改)"),
		g_optCrashGuardCacheMb, g_crashGuardLaunchCacheMb, cacheState);
	CrashGuardEcho(line);
	unsigned used = 0, limit = 0;
	if (MemoryHudReadDc(&used, &limit)) {
		swprintf_s(line, UiText(UiId::CrashGuardReportCacheLive, L"Datacache 实际用量=%.1f MB, 实际上限=%.1f MB"), used / 1048576.0, limit / 1048576.0);
		CrashGuardEcho(line);
	} else CrashGuardEcho(UiText(UiId::CrashGuardCacheUnavailable, L"Datacache: 当前接口不可用，无法核验实际上限。"));
	swprintf_s(line, UiText(UiId::CrashGuardReportIndex, L"index_buffer_size: 保存=%d, 本次启动=%d, 状态=%s (0=不改)"),
		g_optCrashGuardIndexCount, g_crashGuardLaunchIndexCount, indexState);
	CrashGuardEcho(line);
	const char* name = CmdLineHasFlag("-vulkan") ? "shaderapivk.dll" : "shaderapidx9.dll";
	const HMODULE module = GetModuleHandleA(name); // Diagnostic is read-only; never load a backend.
	const int d = CrashGuardShaderDelta(module);
	if (d == 1) {
		CrashGuardEcho(UiText(UiId::CrashGuardIndexUnavailable, L"索引缓冲: 当前模块缺失或版本不匹配，无法核验。")); return;
	}
	__try {
		auto* base = reinterpret_cast<unsigned char*>(module);
		if (!CrashGuardIndexLayout(module, d)) {
			CrashGuardEcho(UiText(UiId::CrashGuardIndexUnavailable, L"索引缓冲: 当前模块缺失或版本不匹配，无法核验。")); return;
		}
		auto* buffer = *reinterpret_cast<unsigned char**>(base + 0xCE488 + 0x1EC);
		unsigned live = 0;
		if (buffer && CrashGuardReadable(buffer, 0x24)) live = *reinterpret_cast<unsigned*>(buffer + 4);
		const unsigned embedded = *reinterpret_cast<unsigned*>(base + 0xCE488 + 0x3C8);
		const unsigned maximum = *reinterpret_cast<unsigned*>(base + 0x8D71 + d);
		swprintf_s(line, UiText(UiId::CrashGuardReportIndexLive, L"索引缓冲实际容量=%u, 内置缓冲容量=%u, 渲染查询上限=%u (0=尚未创建)"), live, embedded, maximum);
		CrashGuardEcho(line);
		if (g_crashGuardLaunchIndexCount) {
			const unsigned expected = (static_cast<unsigned>(g_crashGuardLaunchIndexCount) + 1u) & ~1u;
			if (!live) CrashGuardEcho(UiText(UiId::CrashGuardIndexVerifyPending, L"索引容量核验: 运行时缓冲尚未创建，暂不能确认。"));
			else if (live == expected && embedded == expected && maximum == expected)
				CrashGuardEcho(UiText(UiId::CrashGuardIndexVerifyPass, L"索引容量核验: 三处运行时容量均与本次启动档位一致。"));
			else CrashGuardEcho(UiText(UiId::CrashGuardIndexVerifyMismatch, L"索引容量核验: 运行时容量与本次启动档位不一致，请检查上述状态。"));
		}
		CrashGuardEcho(UiText(UiId::CrashGuardReportIndexExplain, L"65535 档按引擎偶数对齐为 65536；上述容量来自运行时对象，不是 ini 数字，也不代表所有闪退已解决。"));
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		CrashGuardEcho(UiText(UiId::CrashGuardIndexUnavailable, L"索引缓冲: 当前模块缺失或版本不匹配，无法核验。"));
	}
}
static void CrashGuardClearDecalsPump() {
	if (!g_optCrashGuardAutoClearDecals || !g_run.load(std::memory_order_relaxed)
		|| !SkeetoFeaturesOn() || !g_engine || !EngInGame() || EngDrawingLoading()) {
		if (!g_optCrashGuardAutoClearDecals) g_crashGuardClearDecalsImmediate = false;
		return;
	}
	const DWORD now = GetTickCount();
	const DWORD intervalMs = (DWORD)g_optCrashGuardClearDecalsInterval * 1000u;
	const bool due = g_crashGuardClearDecalsImmediate
		|| !g_crashGuardClearDecalsLastAt
		|| now - g_crashGuardClearDecalsLastAt >= intervalMs;
	if (!due) return;
	g_crashGuardClearDecalsImmediate = false;
	g_crashGuardClearDecalsLastAt = now;
	UnlockConCommand("r_cleardecals", 0, kFCvarClientCmdCanExecute);
	EngClientCmdUnrestricted("r_cleardecals");
	static DWORD s_loggedAt = 0;
	if (!s_loggedAt || now - s_loggedAt > 60000u) {
		s_loggedAt = now;
		Log("crashguard: r_cleardecals interval=%ds", g_optCrashGuardClearDecalsInterval);
	}
}

void CrashGuardGamePump() {
	if (!g_run.load(std::memory_order_relaxed) || !g_ready.load(std::memory_order_acquire)) return;
	// A full Paint proves renderer initialization has passed. If its one-shot hook never
	// ran, disarm now instead of applying a surprise patch during a later device reset.
	int armed = kCrashGuardArmed;
	if (g_crashGuardIndexState.compare_exchange_strong(armed, kCrashGuardLate, std::memory_order_acq_rel))
		CrashGuardRestoreIndexEntry();
	const bool report = g_crashGuardStatusRequested.exchange(false, std::memory_order_acq_rel);
	if (g_crashGuardCacheState.load(std::memory_order_acquire) == kCrashGuardPending) {
		const DWORD now = GetTickCount();
		if (now - g_crashGuardStartedAt > 60000u) g_crashGuardCacheState.store(kCrashGuardFailed, std::memory_order_release);
		else if ((!g_crashGuardCacheTryAt || now - g_crashGuardCacheTryAt >= 250u) && !EngDrawingLoading()) {
			g_crashGuardCacheTryAt = now;
			// Reject late injection during a map; budget reductions may evict resources.
			g_crashGuardCacheState.store(EngInGame() ? kCrashGuardLate : CrashGuardApplyCache(), std::memory_order_release);
		}
	}
	if (report) CrashGuardReport();
	CrashGuardClearDecalsPump();
}

void SkCmd_CrashGuardStatus(int*) {
	// Console callback only publishes; validated interface reads run on the known Paint thread.
	g_crashGuardStatusRequested.store(true, std::memory_order_release);
}
