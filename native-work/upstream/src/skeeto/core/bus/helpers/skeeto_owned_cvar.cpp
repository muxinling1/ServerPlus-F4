#include "bus/helpers/skeeto_owned_cvar.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_fcvar_bits.h"
#include <atomic>
#include <cstring>

namespace {
using Ctor = void*(__thiscall*)(void*, const char*, const char*, int, const char*,
	bool, float, bool, float);
using Setter = void(__thiscall*)(void*, float);
using Lookup = void*(__thiscall*)(void*, const char*);

// Retail x86 bounded ConVar overload, verified at the cl_crosshair_red call
// site. Match the argument sequence, vtable loads and callee stack cleanup.
// Absolute vtable operands and the signed call displacement are relocatable.
constexpr char kCtorPattern[] =
	"55 8B EC D9 45 24 8B 55 14 56 8B F1 33 C0 50 51 D9 1C 24 88 46 08 "
	"D9 45 1C 89 46 0C 89 46 10 89 46 14 89 46 04 8B 45 20 50 8B 45 10 "
	"51 8B 4D 18 D9 1C 24 51 8B 4D 0C 52 8B 55 08 50 51 C7 46 18 ?? ?? ?? ?? "
	"52 8B CE C7 06 ?? ?? ?? ?? C7 46 18 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B C6 5E 5D C2 20 00";
constexpr int kSetFloatSlot = 13;
constexpr int kFindCommandBaseSlot = 10;
constexpr int kFindVarSlot = 12;
constexpr int kFCvarRelease = 1 << 19; // retail Create otherwise marks new client vars development-only

struct NativeABI {
	Ctor ctor;
	void** vtable;
	Setter setter;
};
NativeABI abi{};
std::atomic_bool abiReady{false};

struct Storage { alignas(16) unsigned char shell[96]; };
Storage objects[kSkeetoOwnedConVarCapacity]{}; // One background volume and 21 mixer variables.
unsigned used = 0;

Lookup FindBase() {
	auto find = g_cvar ? reinterpret_cast<Lookup>(VGet(g_cvar, kFindCommandBaseSlot)) : nullptr;
	return find && IsExec(reinterpret_cast<void*>(find)) ? find : nullptr;
}
}

void PrepareSkeetoOwnedConVarABI() {
	static bool prepared = false; // Bootstrap is the only caller.
	if (prepared || !GetModuleHandleA("client.dll")) return;
	prepared = true;
	uintptr_t match = 0;
	if (CountPat("client.dll", kCtorPattern, &match, 1) != 1
		|| !IsExec(reinterpret_cast<void*>(match))) {
		Log("WARN: own ConVars skipped: native bounded constructor not uniquely verified");
		return;
	}
	void** primary = nullptr;
	Setter setFloat = nullptr;
	// The operand of the verified primary-table store (C7 06).
	if (!skmem::Copy(&primary, reinterpret_cast<void*>(match + 0x49), sizeof primary)
		|| !primary || !skmem::Copy(&setFloat, primary + kSetFloatSlot, sizeof setFloat)
		|| !setFloat || !IsExec(reinterpret_cast<void*>(setFloat))) {
		Log("WARN: own ConVars skipped: native setter entry unavailable");
		return;
	}
	// Verified float setter consumes [ebp+8] and compares with m_fValue;
	// reject a vtable with a different method order rather than guessing.
	unsigned char shape[11]{};
	const unsigned char wanted[]{0xF3,0x0F,0x10,0x45,0x08,0x56,0x8B,0xF1,0x0F,0x2E,0x46};
	if (!skmem::Copy(shape, reinterpret_cast<const char*>(setFloat) + 0x10, sizeof shape)
		|| std::memcmp(shape, wanted, sizeof shape) != 0) {
		Log("WARN: own ConVars skipped: native float setter ABI did not match");
		return;
	}
	abi = {reinterpret_cast<Ctor>(match), primary, setFloat};
	abiReady.store(true, std::memory_order_release);
}

bool SkeetoOwnedConVarsReady() {
	if (!abiReady.load(std::memory_order_acquire) || !FindBase()) return false;
	// The stock client variable was created by this very overload. Its presence
	// proves the client accessor has registered the module's native variables.
	void* stock = CvarFind("cl_crosshair_red");
	return stock && VGet(stock, kSetFloatSlot) == reinterpret_cast<void*>(abi.setter);
}

bool SkeetoOwnedConVarSetInt(void* var, int value) {
	if (!var || value < 0 || value > 100 || !abiReady.load(std::memory_order_acquire)) return false;
	// Only callers holding an object returned by RegisterSkeetoOwnedIntConVar
	// may use this path. Compare the native float so a fractional console value
	// with the same truncated integer can still be replaced by a slider.
	int n = 0;
	float current = 0.f;
	if (!CvarReadPair(var, &n, &current)) return false;
	if (n != value || current != static_cast<float>(value))
		abi.setter(var, static_cast<float>(value));
	return true;
}

void* RegisterSkeetoOwnedIntConVar(const char* name, const char* help,
	int initial, const char* defaultText, int lo, int hi) {
	auto findBase = FindBase();
	auto findVar = g_cvar ? reinterpret_cast<Lookup>(VGet(g_cvar, kFindVarSlot)) : nullptr;
	if (!findBase || !findVar || !IsExec(reinterpret_cast<void*>(findVar))
		|| used >= sizeof objects / sizeof *objects) return nullptr;
	if (findBase(g_cvar, name)) {
		Log("WARN: own ConVar '%s' skipped: name already registered", name);
		return nullptr;
	}
	void* const object = objects[used++].shell;
	// The native constructor owns the managed string and all internal fields.
	// The fixed outer shell, name, help and default literals live for the process,
	// like built-in client ConVars. Do not destroy them in late DLL detach.
	void* result = abi.ctor(object, name, defaultText, kFCvarArchive | kFCvarRelease, help,
		true, static_cast<float>(lo), true, static_cast<float>(hi));
	void** primary = nullptr;
	// FindVar already looks up the common command hash and checks the type.
	// A linked child cannot pass this exact identity check: the hash returns
	// its canonical registered variable.
	if (result != object || findVar(g_cvar, name) != object
		|| !skmem::Copy(&primary, object, sizeof primary) || primary != abi.vtable) {
		Log("WARN: own ConVar '%s' skipped: native registry identity/type mismatch", name);
		return nullptr;
	}
	const int bounded = initial < lo ? lo : (initial > hi ? hi : initial);
	SkeetoOwnedConVarSetInt(object, bounded);
	return object;
}
