#include "clientux/listen/skeeto_listen_slots.h"
#include "clientux/listen/skeeto_listen_slots_policy.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_listen_local_settings.h"

#include <Windows.h>
#include <cstdint>
#include <cstring>

namespace {
using namespace listen_slots;

// Retail x86 ABI and instruction guards: see the listen-server evidence in
// docs/agent-guides/reverse-engineering-and-disproven-paths.md.
constexpr size_t kListenServer = 0x645558;
constexpr size_t kEngineVtable = 0x37af64;
constexpr size_t kNewGameCall = 0x18ecdb;
constexpr size_t kSpawnEntry = 0x123b20;
constexpr size_t kCapacity = 0x104;
constexpr size_t kCookie = 0x170;
constexpr size_t kLobbySlots = 0x180;
constexpr size_t kRulesVtable = 0x68ea2c;
constexpr size_t kRulesLimitSlot = 0x220;
constexpr size_t kRulesLimitEntry = 0x2db160;

using SpawnFn = bool (__thiscall*)(void*, char*, char*);
using LimitFn = int (__thiscall*)(void*);
SpawnFn g_spawn = nullptr;
LimitFn g_stockLimit = nullptr;
uint8_t* g_server = nullptr;
int g_ownedCapacity = 0;
bool g_directWorld = false;
bool g_attempted = false;
bool g_reportedRulesMismatch = false;
bool g_reportedGameUiMismatch = false;

template <typename T>
T& Field(void* object, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

bool IsDirect(void* server) {
    return DirectSession(Field<int>(server, kLobbySlots), Field<unsigned>(server, kCookie),
        Field<unsigned>(server, kCookie + sizeof(unsigned)));
}

bool ReplaceBytes(void* dst, const void* next, size_t count, bool code) {
    DWORD old = 0;
    if (!VirtualProtect(dst, count, code ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE, &old))
        return false;
    std::memcpy(dst, next, count);
    if (code)
        FlushInstructionCache(GetCurrentProcess(), dst, count);
    DWORD ignored = 0;
    VirtualProtect(dst, count, old, &ignored);
    return true;
}

void SkipInvalidGameUiWarning() {
    auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(L"server.dll"));
    if (!base) return;
    auto* warning = base + kGameUiWarningStart;
    const auto* cleanup = base + kGameUiCleanupStart;
    // Scope is the warning-only branch entered with no bound player. It
    // dereferences a possibly null activator before printing, then falls into
    // the same native SetNextThink and epilogue used for a valid player.
    constexpr uint8_t kWarning[] = {0x8b,0x55,0x08,0x8b,0x82,0x40,0x01,0,0,0x8b,0xc8,0x85,0xc0};
    constexpr uint8_t kCleanup[] = {0x6a,0x00,0x51,0x8b,0xcf,0xd9,0x1c,0x24,0xe8,0x34,0x47,0xf8,0xff};
    if (skmem::ReadableRange(warning - 2, kGameUiCleanupStart - kGameUiWarningStart + 21)
        && warning[-2] == 0xeb && warning[-1] == kGameUiWarningSkip[1] + 2
        && !std::memcmp(cleanup + 6, kCleanup, sizeof(kCleanup))
        && !std::memcmp(warning + 2, kWarning + 2, sizeof(kWarning) - 2)) {
        if (!std::memcmp(warning, kGameUiWarningSkip, sizeof(kGameUiWarningSkip))) return;
        if (!std::memcmp(warning, kWarning, 2)
            && ReplaceBytes(warning, kGameUiWarningSkip, sizeof(kGameUiWarningSkip), true)) {
            Log("listen slots: invalid GameUI deactivation now rejoins native cleanup");
            return;
        }
    }
    if (!g_reportedGameUiMismatch) {
        g_reportedGameUiMismatch = true;
        Log("listen slots: GameUI deactivation unchanged (unsupported server or another hook)");
    }
}

int __fastcall HumanLimitHook(void* rules, void*) {
    // Never change a reserved session, even if a reservation arrived after map start.
    return g_directWorld && ExpandHumanLimit(true, IsDirect(g_server),
        Field<int>(g_server, kCapacity), g_ownedCapacity) ? g_ownedCapacity : g_stockLimit(rules);
}

bool InstallHumanLimit() {
    auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(L"server.dll"));
    if (!base) return false;
    auto** slot = reinterpret_cast<void**>(base + kRulesVtable + kRulesLimitSlot);
    auto* stock = base + kRulesLimitEntry;
    constexpr uint8_t kAdmissionDispatch[] = {0x8b,0x13,0x8b,0x82,0x20,0x02,0,0,0x8b,0xcb,0xff,0xd0,0x3b,0xf8};
    constexpr uint8_t kStockReturn[] = {0x85,0xc0,0xb8,8,0,0,0,0x7f,5,0xb8,4,0,0,0,0xc3};
    const auto* dispatch = base + 0x2d94da;
    const auto* tail = stock + 0x44;
    if (!skmem::ReadableRange(slot, sizeof(*slot)) || !skmem::ReadableRange(dispatch, sizeof(kAdmissionDispatch))
        || !skmem::ReadableRange(tail, sizeof(kStockReturn))
        || std::memcmp(dispatch, kAdmissionDispatch, sizeof(kAdmissionDispatch))
        || std::memcmp(tail, kStockReturn, sizeof(kStockReturn)))
        return false;
    void* const hook = reinterpret_cast<void*>(&HumanLimitHook);
    if (*slot == hook)
        return g_stockLimit == reinterpret_cast<LimitFn>(stock);
    if (*slot != stock) return false;
    g_stockLimit = reinterpret_cast<LimitFn>(stock);
    return ReplaceBytes(slot, &hook, sizeof(hook), false);
}

bool __fastcall SpawnNewGame(void* server, unsigned char background, char* map, char* startSpot) {
    if (server != g_server) return g_spawn(server, map, startSpot);
    g_directWorld = false;
    auto& capacity = Field<int>(server, kCapacity);
    const bool wanted = g_optLocalExpandedSlots && SkeetoFeaturesOn() && !FindCvarVar("sv_setmax");
    const int selected = g_optLocalSlotCapacity;
    const int requested = PlanCapacity(wanted, background != 0, capacity, g_ownedCapacity, selected);
    const bool useExpandedCapacity = wanted && !background && requested == selected
        && (capacity != requested || capacity == g_ownedCapacity);
    if (capacity != requested)
        capacity = requested;
    g_ownedCapacity = useExpandedCapacity ? requested : 0;

    // The engine allocates AI clients regardless of lobby reservation.
    // Preserve existing direct-connect admission without widening lobby admission.
    if (useExpandedCapacity) SkipInvalidGameUiWarning();
    if (useExpandedCapacity && IsDirect(server)) {
        g_directWorld = InstallHumanLimit();
        if (!g_directWorld && !g_reportedRulesMismatch) {
            Log("listen slots: direct human limit unchanged (unsupported rules or another hook)");
            g_reportedRulesMismatch = true;
        }
    }
    const bool ok = g_spawn(server, map, startSpot);
    if (!ok) g_directWorld = false;
    else if (useExpandedCapacity)
        Log("listen slots: local client capacity=%d (AI and humans share this pool)", capacity);
    return ok;
}

// The verified call site uses the Host_NewGame frame pointer. Forward its
// bBackgroundLevel byte in the unused register of the fastcall adapter;
// ECX and the two original stack arguments retain their thiscall ABI.
__declspec(naked) void NewGameBridge() {
    __asm {
        movzx edx, byte ptr [ebp+10h]
        jmp SpawnNewGame
    }
}

bool ArmNewGameCall() {
    auto* engine = reinterpret_cast<uint8_t*>(GetModuleHandleW(L"engine.dll"));
    if (!engine) return false;
    auto* call = engine + kNewGameCall;
    auto* spawn = engine + kSpawnEntry;
    auto* server = engine + kListenServer;
    auto* const vtable = engine + kEngineVtable;
    constexpr uint8_t kCall[] = {0xe8,0x40,0x4e,0xf9,0xff,0x84,0xc0,0x75,0x13};
    constexpr uint8_t kBackground[] = {0x8a,0x45,0x10,0xa2};
    constexpr uint8_t kSpawn[] = {0x55,0x8b,0xec,0x81,0xec,0x80,0x02,0,0};
    constexpr uint8_t kGetCapacity[] = {0x8b,0x81,0x04,0x01,0,0,0xc3};
    const auto* getter = engine + 0x134660;
    if (!skmem::ReadableRange(call - 8, 40) || !skmem::ReadableRange(spawn, sizeof(kSpawn))
        || !skmem::ReadableRange(server, kLobbySlots + sizeof(int))
        || !skmem::ReadableRange(vtable, 6 * sizeof(void*))
        || !skmem::ReadableRange(getter, sizeof(kGetCapacity))
        || call[-8] != 0x6a || call[-7] != 0 || call[-6] != 0x56 || call[-5] != 0xb9
        || std::memcmp(call, kCall, sizeof(kCall))
        || std::memcmp(call + 28, kBackground, sizeof(kBackground))
        || std::memcmp(spawn, kSpawn, sizeof(kSpawn))
        || Field<uint8_t*>(server, 0) != vtable
        || Field<const uint8_t*>(vtable, 5 * sizeof(void*)) != getter
        || std::memcmp(getter, kGetCapacity, sizeof(kGetCapacity)))
        return false;
    uint8_t* expectedServer = nullptr;
    std::memcpy(&expectedServer, call - 4, sizeof(expectedServer));
    if (expectedServer != server) return false;

    // Leave the dormant hooks resident until process exit; no engine writes
    // during module or process teardown.
    HMODULE pinned = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&NewGameBridge), &pinned))
        return false;
    g_server = server;
    g_spawn = reinterpret_cast<SpawnFn>(spawn);
    const auto rel = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(&NewGameBridge) - reinterpret_cast<uintptr_t>(call + 5));
    return ReplaceBytes(call + 1, &rel, sizeof(rel), true);
}
}

void ListenSlots31ArmOnPaint() {
    if (!g_optLocalExpandedSlots || g_attempted) return;
    g_attempted = true;
    if (!ArmNewGameCall())
        Log("listen slots: unsupported engine build or map hook already owned");
}
