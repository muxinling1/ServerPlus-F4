#include "clientux/listen/skeeto_listen_smoker_gate.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_listen_local_settings.h"

#include <windows.h>
#include <cstring>

namespace listen_smoker {
namespace {
// Steam L4D2 x86 server.dll SHA-256 6c543884961f87b8a86cebfc980eabc8501b63387397f1ee583d9e32cecc9950.
// SpawnSpecial's Smoker table row points to the same cdecl NextBot factory used
// by bot replacement. Its checked callers already treat nullptr as no spawn.
constexpr DWORD kServerStamp = 0x6AFCCCA0;
constexpr DWORD kServerImageSize = 0x982000;
constexpr std::size_t kFactoryRva = 0x2FDA10;
constexpr std::size_t kFactoryThunkRva = 0x359190;
constexpr std::size_t kSmokerTableRowRva = 0x7B00FC;
constexpr std::size_t kSmokerNameRva = 0x685A94;

HMODULE g_owner = nullptr;
volatile LONG* g_entry = nullptr;

volatile LONG* ResolveFactory(HMODULE module) {
    if (!module) return nullptr;
    const auto* base = reinterpret_cast<const unsigned char*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (pe->FileHeader.Machine != IMAGE_FILE_MACHINE_I386
        || pe->FileHeader.TimeDateStamp != kServerStamp
        || pe->OptionalHeader.SizeOfImage != kServerImageSize) return nullptr;
    const auto* thunk = base + kFactoryThunkRva;
    const auto* name = base + kSmokerNameRva;
    const auto* row = reinterpret_cast<const void* const*>(base + kSmokerTableRowRva);
    if (row[0] != thunk || row[1] != name || std::memcmp(name, "Smoker", 7) != 0) return nullptr;
    constexpr unsigned char kThunk[] = {0x55, 0x8B, 0xEC, 0x5D, 0xE9};
    if (std::memcmp(thunk, kThunk, sizeof(kThunk)) != 0) return nullptr;
    std::int32_t displacement = 0;
    std::memcpy(&displacement, thunk + sizeof(kThunk), sizeof(displacement));
    if (static_cast<std::intptr_t>(kFactoryThunkRva) + 9 + displacement != kFactoryRva) return nullptr;
    return reinterpret_cast<volatile LONG*>(const_cast<unsigned char*>(base + kFactoryRva));
}

enum class Write { Swapped, NotOwned, Failed };
Write ReplaceEntry(volatile LONG* entry, std::uint32_t expected, std::uint32_t replacement) {
    auto* address = const_cast<LONG*>(entry);
    DWORD old = 0;
    if (!VirtualProtect(address, sizeof(*entry), PAGE_EXECUTE_READWRITE, &old)) return Write::Failed;
    const auto prior = static_cast<std::uint32_t>(InterlockedCompareExchange(
        entry, static_cast<LONG>(replacement), static_cast<LONG>(expected)));
    if (prior == expected) FlushInstructionCache(GetCurrentProcess(), address, sizeof(*entry));
    DWORD discard = 0;
    VirtualProtect(address, sizeof(*entry), old, &discard);
    return prior == expected ? Write::Swapped : Write::NotOwned;
}
}

void EndLevel() {
    if (!g_entry) return;
    if (GetModuleHandleW(L"server.dll") == g_owner
        && ReplaceEntry(g_entry, kBlockedEntry, kStockEntry) == Write::Failed) {
        Log("listen smoker: could not restore factory on server level boundary");
        return;
    }
    g_entry = nullptr;
    g_owner = nullptr;
}

void BeforeLevelInit(bool background) {
    EndLevel();
    if (g_entry || !g_optLocalBlockSmoker || background || !SkeetoFeaturesOn()) return;
    const char* mode = ReadMpGamemode();
    if (!mode || !WantsMap(true, true, false, mode)) return;
    HMODULE module = GetModuleHandleW(L"server.dll");
    auto* entry = ResolveFactory(module);
    // 55 8B EC => 33 C0 C3 (return nullptr); preserve the next byte.
    // No jump back into Skeeto, and never overwrite a different hook.
    if (!entry || ReplaceEntry(entry, kStockEntry, kBlockedEntry) != Write::Swapped) {
        Log("listen smoker: recognized stock factory required; no spawn block applied");
        return;
    }
    g_entry = entry;
    g_owner = module;
    Log("listen smoker: AI factory blocked for %s", mode);
}
}
