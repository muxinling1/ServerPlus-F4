// Platform engine / cvar helpers (Phase F wave 1 + 2). Decls in skeeto_engine_helpers.h.
#include "bus/helpers/skeeto_engine_helpers.h"
#include "shared/skeeto_fcvar_bits.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_trace_types.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern void* g_engineVgui;
extern void* g_engineSound;
extern bool g_emitSoundOk;
extern int g_emitSoundIdx;
extern int g_localUserId;
extern DWORD g_lastLocalUidRefreshAt;
static constexpr int kEngWorldToScreenMatrix = 37;

using ClientCmdFn = void(__thiscall*)(void*, const char*);
using FindCmdBaseFn = void*(__thiscall*)(void*, const char*);
using RemoveFlagsFn = void(__thiscall*)(void*, int);
using AddFlagsFn = void(__thiscall*)(void*, int);
using GetFlagsFn = int(__thiscall*)(void*);

static bool g_overlayCmdUnlocked = false;

__declspec(noinline) bool IfaceAlive(void* inst) {
	const uintptr_t site = (uintptr_t)_ReturnAddress();
	void** vt = nullptr;
	if (!skmem::CopyAt(&vt, inst, sizeof(vt), site)) return false;
	void* fn0 = nullptr;
	if (!skmem::CopyAt(&fn0, vt, sizeof(fn0), site)) return false;
	return skmem::ExecutableAt(fn0, site);
}

int EngLocal() {
	if (!g_engine) return 0;
	using Fn = int(__thiscall*)(void*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!IfaceAlive(g_engine)) return 0;
		s_fn = (Fn)VGet(g_engine, 12);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return 0;
		}
	}
	return s_fn(g_engine);
}
float EngLastTimeStamp() {
	if (!g_engine) return 0.f;
	using Fn = float(__thiscall*)(void*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!IfaceAlive(g_engine)) return 0.f;
		s_fn = (Fn)VGet(g_engine, 15); // GetLastTimeStamp
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return 0.f;
		}
	}
	return s_fn(g_engine);
}
int EngPlayerForUserID(int id) {
	using Fn = int(__thiscall*)(void*, int);
	return ((Fn)VGet(g_engine, 9))(g_engine, id);
}
bool EngInGame() {
	if (!g_engine) return false;
	using Fn = bool(__thiscall*)(void*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!IfaceAlive(g_engine)) return false;
		s_fn = (Fn)VGet(g_engine, 26);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return false;
		}
	}
	return s_fn(g_engine);
}
bool EngDrawingLoading() {
	if (!g_engine) return false;
	using Fn = bool(__thiscall*)(void*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!IfaceAlive(g_engine)) return false;
		s_fn = (Fn)VGet(g_engine, 28); // IsDrawingLoadingImage
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return false;
		}
	}
	return s_fn(g_engine);
}
bool EngConnected() {
	if (!g_engine) return false;
	using Fn = bool(__thiscall*)(void*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!IfaceAlive(g_engine)) return false;
		s_fn = (Fn)VGet(g_engine, 27);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return false;
		}
	}
	return s_fn(g_engine);
}

int ConVarReadIntBounded(void* var, int lo, int hi) {
	if (!var) return lo - 1;
	// L4D2 ConVar: ConCommandBase (flags @ 0x14) + IConVar vptr, then m_pParent / m_Value.m_nValue.
	static const int kParentOff[] = { 0x1C, 0x18 };
	static const int kValueOff[] = { 0x30, 0x2C };
	for (int i = 0; i < 2; ++i) {
		void* parent = *(void**)((uint8_t*)var + kParentOff[i]);
		if (!parent) parent = var;
		// Callers poll this every Paint or every 100 ms: a guarded read, never a page query.
		int v = 0;
		if (!skmem::Copy(&v, (uint8_t*)parent + kValueOff[i], sizeof(v))) continue;
		if (v >= lo && v <= hi) return v;
	}
	return lo - 1;
}

void EngGetViewAngles(float* pitchYawRoll) {
	if (!g_engine || !pitchYawRoll) return;
	using Fn = void(__thiscall*)(void*, float*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		s_fn = (Fn)VGet(g_engine, 19);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return;
		}
	}
	s_fn(g_engine, pitchYawRoll);
}
void EngSetViewAngles(const float* pitchYawRoll) {
	if (!g_engine || !pitchYawRoll) return;
	using Fn = void(__thiscall*)(void*, const float*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		s_fn = (Fn)VGet(g_engine, 20);
		if (!s_fn || !IsExec((void*)s_fn)) { s_fn = nullptr; return; }
	}
	s_fn(g_engine, pitchYawRoll);
}
void EngClientCmd(const char* cmd) {
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!g_engine || !IfaceAlive(g_engine) || !cmd || !cmd[0]) return;
	auto fn = (ClientCmdFn)VGet(g_engine, 7);
	if (fn && IsExec((void*)fn))
		fn(g_engine, cmd);
}

void EngClientCmdUnrestricted(const char* cmd) {
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!g_engine || !IfaceAlive(g_engine) || !cmd || !cmd[0]) return;
	static int s_idx = 107;
	auto fn = (ClientCmdFn)VGet(g_engine, s_idx);
	if ((!fn || !IsExec((void*)fn)) && s_idx == 107) {
		static const int kAlt[] = { 105, 106, 108, 104 };
		for (int i = 0; i < 4; ++i) {
			auto altFn = (ClientCmdFn)VGet(g_engine, kAlt[i]);
			if (altFn && IsExec((void*)altFn)) {
				s_idx = kAlt[i];
				fn = altFn;
				Log("engine: ClientCmd_Unrestricted idx=%d", s_idx);
				break;
			}
		}
	}
	if (fn && IsExec((void*)fn))
		fn(g_engine, cmd);
}

const char* EngLookupBinding(const char* binding) {
	if (!g_run.load(std::memory_order_relaxed)) return nullptr;
	if (!g_engine || !IfaceAlive(g_engine) || !binding || !binding[0]) return nullptr;
	using Fn = const char*(__thiscall*)(void*, const char*);
	auto fn = (Fn)VGet(g_engine, 22); // IVEngineClient::Key_LookupBinding
	return (fn && IsExec((void*)fn)) ? fn(g_engine, binding) : nullptr;
}
bool UnlockConCommand(const char* name, int clearFlags, int setFlags) {
	if (!g_cvar || !name || !name[0]) return false;
	auto findFn = (FindCmdBaseFn)VGet(g_cvar, 10);
	if (!findFn || !IsExec((void*)findFn)) {
		Log("UnlockCmd(%s): FindCommandBase invalid", name);
		return false;
	}
	void* cmd = findFn(g_cvar, name);
	if (!cmd) {
		Log("UnlockCmd(%s): not found", name);
		return false;
	}
	auto getFlags = (GetFlagsFn)VGet(cmd, 5);
	auto removeFlags = (RemoveFlagsFn)VGet(cmd, 4);
	auto addFlags = (AddFlagsFn)VGet(cmd, 3);
	int before = (getFlags && IsExec((void*)getFlags)) ? getFlags(cmd) : -1;
	if (before >= 0 && !(before & clearFlags) && (!setFlags || (before & setFlags)))
		return true;
	if (clearFlags && removeFlags && IsExec((void*)removeFlags))
		removeFlags(cmd, clearFlags);
	if (setFlags && addFlags && IsExec((void*)addFlags))
		addFlags(cmd, setFlags);
	// Fallback direct flag poke if virtuals look wrong
	if (before >= 0 && getFlags && IsExec((void*)getFlags)) {
		int mid = getFlags(cmd);
		if (clearFlags && (mid & clearFlags)) {
			int* pFlags = (int*)((uint8_t*)cmd + 0x14);
			*pFlags &= ~clearFlags;
		}
		if (setFlags && !(getFlags(cmd) & setFlags)) {
			int* pFlags = (int*)((uint8_t*)cmd + 0x14);
			*pFlags |= setFlags;
		}
	}
	int after = (getFlags && IsExec((void*)getFlags)) ? getFlags(cmd) : -1;
	Log("UnlockCmd(%s): flags 0x%X -> 0x%X", name, before, after);
	return true;
}

void UnlockOverlayCommand() {
	if (g_overlayCmdUnlocked || !g_cvar) return;
	bool a = UnlockConCommand("r_screenoverlay", kFCvarCheat, kFCvarClientCmdCanExecute);
	bool b = UnlockConCommand("play", kFCvarCheat, kFCvarClientCmdCanExecute);
	UnlockConCommand("playvol", kFCvarCheat, kFCvarClientCmdCanExecute);
	g_overlayCmdUnlocked = a || b;
}


void CvarSetInt(const char* name, int value) {
	if (!name || !name[0]) return;
	char buf[48]{};
	snprintf(buf, sizeof(buf), "%d", value);
	CvarWriteValue(name, buf);
}

void CvarSetFloatValue(const char* name, float value) {
	if (!name || !name[0]) return;
	char buf[48]{};
	snprintf(buf, sizeof(buf), "%g", (double)value);
	CvarWriteValue(name, buf);
}

void* CvarFind(const char* name) {
	if (!g_cvar || !name || !name[0]) return nullptr;
	using FindVarFn = void*(__thiscall*)(void*, const char*);
	auto fn = (FindVarFn)VGet(g_cvar, 12);
	if (!fn || !IsExec((void*)fn)) return nullptr;
	return fn(g_cvar, name);
}

// Retail x86 layout, corroborated by the stock ConVar constructor and
// public string setter in engine.dll/client.dll/server.dll/materialsystem.dll.
namespace {
constexpr ptrdiff_t kCvarFlags = 0x14;
constexpr ptrdiff_t kCvarIConVar = 0x18;
constexpr ptrdiff_t kCvarParent = 0x1c;
constexpr ptrdiff_t kCvarString = 0x24;
constexpr ptrdiff_t kCvarStringCapacity = 0x28;
constexpr ptrdiff_t kCvarFloat = 0x2c;
constexpr ptrdiff_t kCvarInt = 0x30;
constexpr int kCvarProtected = 1 << 5;
constexpr int kCvarNeverAsString = 1 << 12;
// Engine dispatch handles these policies/transformations before SetValue.
// Do not duplicate or bypass them in the direct ordinary-client path.
constexpr int kCvarNeedsEnginePolicy = kFCvarDevOnly | kFCvarGameDll | kFCvarHidden
	| kCvarProtected | (1 << 6) /* SPONLY */ | (1 << 8) /* NOTIFY */
	| (1 << 9) /* USERINFO */ | (1 << 10) /* PRINTABLEONLY */ | kCvarNeverAsString
	| kFCvarReplicated | kFCvarCheat | (1 << 15) /* SS */ | (1 << 18) /* SS_ADDED */
	| (1 << 20) /* RELOAD_MATERIALS */ | (1 << 21) /* RELOAD_TEXTURES */
	| (1 << 22) /* NOT_CONNECTED */ | (1 << 23) /* MATERIAL_SYSTEM_THREAD */;
constexpr int kCvarIConVarSetStringSlot = 3;
constexpr int kCvarInternalSetStringSlot = 12;
using CvarStringSetter = void(__thiscall*)(void*, const char*);

bool CvarReadNativeTarget(void* var, uint8_t*& root, int& flags) {
	if (!var) return false;
	const auto* bytes = static_cast<const uint8_t*>(var);
	if (!skmem::Copy(&root, bytes + kCvarParent, sizeof(root)) || !root
		|| !skmem::Copy(&flags, bytes + kCvarFlags, sizeof(flags)))
		return false;
	if (root != bytes) {
		uint8_t* canonical = nullptr;
		int rootFlags = 0;
		if (!skmem::Copy(&canonical, root + kCvarParent, sizeof(canonical)) || canonical != root
			|| !skmem::Copy(&rootFlags, root + kCvarFlags, sizeof(rootFlags)))
			return false;
		flags |= rootFlags;
	}
	return true;
}

bool CvarReadNativeValue(const uint8_t* root, char* out, size_t cap) {
	const char* str = nullptr;
	int allocated = 0;
	if (!skmem::Copy(&str, root + kCvarString, sizeof(str)) || !str
		|| !skmem::Copy(&allocated, root + kCvarStringCapacity, sizeof(allocated)) || allocated <= 0)
		return false;
	const size_t count = static_cast<size_t>(allocated) < cap ? static_cast<size_t>(allocated) : cap;
	if (skmem::Copy(out, str, count) && std::memchr(out, 0, count)) return true;
	out[0] = 0;
	return false;
}

bool CvarReadNativeNumeric(const uint8_t* root, CvarValueSnapshot& value) {
	return skmem::Copy(&value.number, root + kCvarFloat, sizeof(value.number))
		&& skmem::Copy(&value.integer, root + kCvarInt, sizeof(value.integer));
}
bool CvarNumericMatches(const uint8_t* root, const CvarValueSnapshot& baseline) {
	CvarValueSnapshot observed;
	return CvarReadNativeNumeric(root, observed)
		&& observed.number == baseline.number && observed.integer == baseline.integer;
}

CvarStringSetter CvarVerifiedStringSetter(void* iconvar, const uint8_t* root) {
	void** secondary = nullptr;
	void** primary = nullptr;
	void* setter = nullptr;
	void* internal = nullptr;
	if (!skmem::Copy(&secondary, iconvar, sizeof(secondary)) || !secondary
		|| !skmem::Copy(&setter, secondary + kCvarIConVarSetStringSlot, sizeof(setter))
		|| !setter || !IsExec(setter)
		|| !skmem::Copy(&primary, root, sizeof(primary)) || !primary
		|| !skmem::Copy(&internal, primary + kCvarInternalSetStringSlot, sizeof(internal))
		|| !internal || !IsExec(internal))
		return nullptr;
	// IConVar thunk reads m_pParent and tail-calls slot 12; the implementation
	// consumes a string pointer and tests the material thread flags.
	constexpr uint8_t thunk[]{0x55,0x8b,0xec,0x8b,0x49,0x04,0x8b,0x01,0x8b,0x40,0x30,0x5d,0xff,0xe0};
	constexpr uint8_t body[]{0x56,0x8b,0xf1,0x8b,0x06,0x8b,0x50,0x08,0x57,0x8b,0x7d,0x08,0x68,0x00,0x00,0xb0,0x00,0xff,0xd2};
	uint8_t shape[sizeof(body)]{};
	if (!skmem::Copy(shape, setter, sizeof(thunk)) || std::memcmp(shape, thunk, sizeof(thunk))
		|| !skmem::Copy(shape, static_cast<const uint8_t*>(internal) + 0x10, sizeof(body))
		|| std::memcmp(shape, body, sizeof(body)))
		return nullptr;
	return reinterpret_cast<CvarStringSetter>(setter);
}
}

bool CvarReadNativeText(void* var, char* out, size_t cap) {
	if (!out || cap == 0) return false;
	out[0] = 0;
	uint8_t* root = nullptr;
	int flags = 0;
	return CvarReadNativeTarget(var, root, flags) && !(flags & (kCvarProtected | kCvarNeverAsString))
		&& CvarReadNativeValue(root, out, cap);
}

bool CvarReadValueSnapshot(void* var, CvarValueSnapshot& snapshot) {
	uint8_t* root = nullptr;
	int flags = 0;
	return CvarReadNativeTarget(var, root, flags) && !(flags & (kCvarProtected | kCvarNeverAsString))
		&& CvarReadNativeValue(root, snapshot.text, sizeof(snapshot.text))
		&& CvarReadNativeNumeric(root, snapshot);
}

bool CvarMatchesNumericSnapshot(void* var, const CvarValueSnapshot& snapshot) {
	uint8_t* root = nullptr;
	int flags = 0;
	return CvarReadNativeTarget(var, root, flags) && !(flags & (kCvarProtected | kCvarNeverAsString))
		&& CvarNumericMatches(root, snapshot);
}

bool CvarCanSetNativeClientText(void* var) {
	uint8_t* root = nullptr;
	int flags = 0;
	return CvarReadNativeTarget(var, root, flags) && !(flags & kCvarNeedsEnginePolicy)
		&& CvarVerifiedStringSetter(static_cast<uint8_t*>(var) + kCvarIConVar, root);
}

static CvarTextResult CvarSetNativeClientTextImpl(void* var, const char* value, char* actual, size_t cap,
	const CvarValueSnapshot* baseline) {
	if (!actual || cap == 0) return CvarTextResult::Unavailable;
	actual[0] = 0;
	if (!value || strnlen_s(value, kCvarNativeTextCapacity) >= kCvarNativeTextCapacity)
		return CvarTextResult::Unavailable;
	uint8_t* root = nullptr;
	int flags = 0;
	if (!CvarReadNativeTarget(var, root, flags))
		return CvarTextResult::Unavailable;
	if (flags & kCvarNeedsEnginePolicy)
		return CvarTextResult::Restricted;
	if (!CvarReadNativeValue(root, actual, cap))
		return CvarTextResult::Unavailable;
	// A legacy numeric write can leave the old text behind even after flags change.
	if (std::strcmp(value, actual) != 0 || (baseline && !CvarNumericMatches(root, *baseline))) {
		auto* iconvar = static_cast<uint8_t*>(var) + kCvarIConVar;
		const auto setter = CvarVerifiedStringSetter(iconvar, root);
		if (!setter) return CvarTextResult::Unavailable;
		setter(iconvar, value);
		if (!CvarReadNativeText(var, actual, cap))
			return CvarTextResult::Unavailable;
	}
	if (baseline && (std::strcmp(value, actual) != 0 || !CvarMatchesNumericSnapshot(var, *baseline)))
		return CvarTextResult::Unavailable;
	return CvarTextResult::Applied;
}

CvarTextResult CvarSetNativeClientText(void* var, const char* value, char* actual, size_t cap) {
	return CvarSetNativeClientTextImpl(var, value, actual, cap, nullptr);
}

CvarTextResult CvarRestoreNativeClientValue(void* var, const CvarValueSnapshot& baseline) {
	char actual[kCvarNativeTextCapacity]{};
	return CvarSetNativeClientTextImpl(var, baseline.text, actual, sizeof(actual), &baseline);
}

int CvarGetIntRange(const char* name, int lo, int hi, int fallback) {
	int v = ConVarReadIntBounded(CvarFind(name), lo, hi);
	if (v < lo || v > hi) return fallback;
	return v;
}

void* CvarParent(void* var) {
	if (!var) return nullptr;
	static const int kParentOff[] = { 0x1C, 0x18 };
	for (int i = 0; i < 2; ++i) {
		void* parent = *(void**)((uint8_t*)var + kParentOff[i]);
		if (parent && PtrCommitted(parent))
			return parent;
	}
	return var;
}

int CvarFlagsOf(void* var) {
	if (!var || !PtrCommitted(var)) return 0;
	if (IfaceAlive(var)) {
		auto getFlags = (GetFlagsFn)VGet(var, 5);
		if (getFlags && IsExec((void*)getFlags))
			return getFlags(var);
	}
	return *(int*)((uint8_t*)var + 0x14);
}

void CvarWriteFlags(void* var, int flags) {
	if (var && PtrCommitted(var))
		*(int*)((uint8_t*)var + 0x14) = flags;
	void* parent = CvarParent(var);
	if (parent && parent != var && PtrCommitted(parent))
		*(int*)((uint8_t*)parent + 0x14) = flags;
}
static int CvarPickValueLayout(void* parent) {
	if (!parent) return 0;
	static const int kNOff[] = { 0x30, 0x2C };
	static const int kFOff[] = { 0x2C, 0x28 };
	for (int i = 0; i < 2; ++i) {
		if (!PtrCommitted((uint8_t*)parent + kNOff[i]) || !PtrCommitted((uint8_t*)parent + kFOff[i]))
			continue;
		const float f = *(float*)((uint8_t*)parent + kFOff[i]);
		if (f == f && f > -1.0e8f && f < 1.0e8f)
			return i;
	}
	return 0;
}

bool CvarReadPair(void* var, int* nOut, float* fOut) {
	void* parent = CvarParent(var);
	if (!parent) return false;
	static const int kNOff[] = { 0x30, 0x2C };
	static const int kFOff[] = { 0x2C, 0x28 };
	const int i = CvarPickValueLayout(parent);
	if (!PtrCommitted((uint8_t*)parent + kNOff[i]) || !PtrCommitted((uint8_t*)parent + kFOff[i]))
		return false;
	if (nOut) *nOut = *(int*)((uint8_t*)parent + kNOff[i]);
	if (fOut) *fOut = *(float*)((uint8_t*)parent + kFOff[i]);
	return true;
}

bool CvarPokePair(void* var, int n, float f) {
	void* parent = CvarParent(var);
	if (!parent) return false;
	static const int kNOff[] = { 0x30, 0x2C };
	static const int kFOff[] = { 0x2C, 0x28 };
	const int i = CvarPickValueLayout(parent);
	uint8_t* pn = (uint8_t*)parent + kNOff[i];
	uint8_t* pf = (uint8_t*)parent + kFOff[i];
	if (!PtrCommitted(pn) || !PtrCommitted(pf))
		return false;
	DWORD old = 0;
	if (VirtualProtect(pn, 4, PAGE_READWRITE, &old)) {
		*(int*)pn = n;
		DWORD tmp = 0;
		VirtualProtect(pn, 4, old, &tmp);
	} else {
		skmem::NoteFault((uintptr_t)_ReturnAddress());
		return false;
	}
	old = 0;
	if (VirtualProtect(pf, 4, PAGE_READWRITE, &old)) {
		*(float*)pf = f;
		DWORD tmp = 0;
		VirtualProtect(pf, 4, old, &tmp);
	} else {
		skmem::NoteFault((uintptr_t)_ReturnAddress());
		return false;
	}
	return true;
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
bool CvarPokeFloatValue(void* var, float v) {
	void* parent = CvarParent(var);
	if (!parent || !PtrCommitted(parent)) return false;
	uint8_t* p = (uint8_t*)parent;
	if (!PtrCommitted(p + 0x30)) return false;
	if (!ListenPokeFloat((float*)(p + 0x2C), v)) return false;
	// GetFloat reads +0x2C. Do not smash m_nValue to 0 for 0.066 — only write n for whole numbers.
	if (v == (float)(int)v && PtrCommitted(p + 0x30)) {
		const int ni = (int)v;
		DWORD old = 0;
		if (VirtualProtect(p + 0x30, 4, PAGE_READWRITE, &old)) {
			*(int*)(p + 0x30) = ni;
			DWORD tmp = 0;
			VirtualProtect(p + 0x30, 4, old, &tmp);
		} else {
			skmem::NoteFault((uintptr_t)_ReturnAddress());
			return false;
		}
	}
	const int slen = *(int*)(p + 0x28);
	char* str = *(char**)(p + 0x24);
	if (slen >= 4 && slen <= 64 && str && PtrCommitted(str)) {
		char tmp[32]{};
		snprintf(tmp, sizeof(tmp), "%g", v);
		const size_t n = strlen(tmp);
		if (n + 1 <= (size_t)slen)
			memcpy(str, tmp, n + 1);
	}
	return true;
}
bool CvarWriteValue(const char* name, const char* value) {
	if (!name || !name[0] || !value) return false;
	void* var = CvarFind(name);
	if (!var) return false;
	const int flagsBefore = CvarFlagsOf(var);
	const int clear = kFCvarCheat | kFCvarDevOnly | kFCvarHidden;
	const bool wasBlocked = (flagsBefore & clear) != 0;
	UnlockConCommand(name, clear, kFCvarClientCmdCanExecute);

	char* end = nullptr;
	const float want = strtof(value, &end);
	const bool numeric = end && end != value && *end == '\0' && want == want;

	if (numeric) {
		CvarPokeFloatValue(var, want);
		if (!wasBlocked) {
			char cmd[288]{};
			snprintf(cmd, sizeof(cmd), "%s %s", name, value);
			EngClientCmd(cmd);
			int n = 0;
			float f = 0.f;
			if (!CvarReadPair(var, &n, &f) || fabsf(f - want) > 0.001f)
				CvarPokeFloatValue(var, want);
		}
	} else {
		char cmd[288]{};
		snprintf(cmd, sizeof(cmd), "%s %s", name, value);
		EngClientCmd(cmd);
	}

	CvarWriteFlags(var, flagsBefore);
	return true;
}
void* EntGet(int i) {
	using Fn = void*(__thiscall*)(void*, int);
	return ((Fn)VGet(g_entlist, 3))(g_entlist, i);
}
void* EntNetworkable(int i) {
	using Fn = void*(__thiscall*)(void*, int);
	return ((Fn)VGet(g_entlist, 0))(g_entlist, i);
}
int EntHighestIndex() {
	using Fn = int(__thiscall*)(void*);
	return ((Fn)VGet(g_entlist, 6))(g_entlist);
}


bool ClientUiNextMessage(MSG* msg, const std::atomic_bool& running) {
	while (g_run.load(std::memory_order_acquire) && running.load(std::memory_order_acquire)) {
		if (PeekMessageW(msg, nullptr, 0, 0, PM_REMOVE)) return msg->message != WM_QUIT;
		const DWORD wait = MsgWaitForMultipleObjects(1, &g_clientUiStopEvent, FALSE, INFINITE, QS_ALLINPUT);
		if (wait == WAIT_OBJECT_0) return false;
		if (wait != WAIT_OBJECT_0 + 1) { ++g_clientUiWaitFaults; return false; }
	}
	return false;
}
bool EngGameUiVisible() {
	if (!g_engineVgui) return false;
	using Fn = bool(__thiscall*)(void*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!IfaceAlive(g_engineVgui)) return false;
		s_fn = (Fn)VGet(g_engineVgui, 2); // IEngineVGui::IsGameUIVisible
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return false;
		}
	}
	return s_fn(g_engineVgui);
}


// Client gpGlobals->curtime — needed for temp-HP decay (m_healthBufferTime).
float EngClientCurTime() {
	static float* s_cur = nullptr;
	static bool s_tried = false;
	if (!s_tried) {
		s_tried = true;
		const uintptr_t hit = FindPat("client.dll", "A1 ?? ?? ?? ?? D9 40 0C 51 D9 1C 24 57");
		if (hit) {
			void** pp = *(void***)(hit + 1);
			if (pp && PtrCommitted(pp) && *pp && PtrCommitted((uint8_t*)*pp + 0x0C))
				s_cur = (float*)((uint8_t*)*pp + 0x0C);
		}
	}
	if (s_cur && PtrCommitted(s_cur)) {
		const float t = *s_cur;
		if (t == t && t > 0.f && t < 1.0e8f)
			return t;
	}
	return EngLastTimeStamp();
}

void AngleVectors(float pitch, float yaw, float* forward) {
	const float deg = 0.01745329251f;
	float p = pitch * deg, y = yaw * deg;
	float cp = cosf(p), sp = sinf(p), cy = cosf(y), sy = sinf(y);
	forward[0] = cp * cy;
	forward[1] = cp * sy;
	forward[2] = -sp;
}
bool LocalPlayWorldToScreen(const float* world, float* outSx, float* outSy, int sw, int sh) {
	if (!g_engine || !world || !outSx || !outSy || sw < 8 || sh < 8) return false;
	using MatFn = const float*(__thiscall*)(void*);
	static MatFn s_getM = nullptr;
	if (!s_getM) {
		s_getM = (MatFn)VGet(g_engine, kEngWorldToScreenMatrix);
		if (!s_getM || !IsExec((void*)s_getM)) {
			s_getM = nullptr;
			return false;
		}
	}
	const float* m = s_getM(g_engine);
	if (!m) return false;
	const float x = world[0], y = world[1], z = world[2];
	const float w = m[12] * x + m[13] * y + m[14] * z + m[15];
	if (w < 0.001f) return false;
	const float inv = 1.f / w;
	const float nx = (m[0] * x + m[1] * y + m[2] * z + m[3]) * inv;
	const float ny = (m[4] * x + m[5] * y + m[6] * z + m[7]) * inv;
	*outSx = (sw * 0.5f) + (0.5f * nx * sw) + 0.5f;
	*outSy = (sh * 0.5f) - (0.5f * ny * sh) + 0.5f;
	return *outSx > -80.f && *outSx < sw + 80.f && *outSy > -80.f && *outSy < sh + 80.f;
}
// IRecipientFilter (MSVC vtable[0]=dtor) — local player only.
struct SkRcptFilter {
	virtual ~SkRcptFilter() {}
	virtual bool IsReliable() { return false; }
	virtual bool IsInitMessage() { return false; }
	virtual int GetRecipientCount() { return 1; }
	virtual int GetRecipientIndex(int) {
		const int local = g_engine ? EngLocal() : 1;
		return local > 0 ? local : 1;
	}
};

// EmitSound(CHAN_STATIC family, ATTN_NONE): same SFX bus as gunfire UI, full loudness at 1.0.
// EmitAmbientSound was much quieter (ambient ducking in L4D2 combat).
// SfxEmitBus → skeeto_engine_helpers.h

bool EngEmitLocalSfxBus(const char* sample, float vol, SfxEmitBus bus, int pitch) {
	if (!g_emitSoundOk || !g_engineSound || !sample || !sample[0]) return false;
	using Fn = void(__thiscall*)(void*, void*, int, int, const char*,
		float, float, int, int,
		const float*, const float*, void*, bool, float, int);
	auto fn = (Fn)VGet(g_engineSound, g_emitSoundIdx);
	if (!fn || !IsExec((void*)fn)) {
		g_emitSoundOk = false;
		return false;
	}
	if (vol < 0.f) vol = 0.f;
	if (vol > 1.f) vol = 1.f;
	if (pitch < 1) pitch = 1;
	if (pitch > 255) pitch = 255;

	SkRcptFilter filter;
	// Separate rotating pools so delayed shell/clank SFX cannot stomp kill feedback.
	static unsigned s_rotKill = 0;
	static unsigned s_rotUx = 0;
	int chan = 152; // Dedicated channel outside both rotating pools.
	if (bus == SfxEmitBus::KillFeedback)
		chan = 136 + (int)(s_rotKill++ & 7);
	else if (bus == SfxEmitBus::ClientUx)
		chan = 144 + (int)(s_rotUx++ & 7);

	fn(g_engineSound, &filter,
		-1,   // SOUND_FROM_LOCAL_PLAYER
		chan,
		sample,
		vol,
		0.0f, // ATTN_NONE
		0,
		pitch,
		nullptr, nullptr, nullptr,
		true,
		0.0f,
		-1);
	return true;
}

bool EngEmitLocalSfx(const char* sample, float vol) {
	return EngEmitLocalSfxBus(sample, vol, SfxEmitBus::KillFeedback);
}
float NetGraphHudChanFloat(void* nc, int slot, int flow, float lo, float hi) {
	if (!nc || !ListenPtrLooksObject(nc)) return -1.f;
	using Fn = float(__thiscall*)(void*, int);
	auto fn = (Fn)VGet(nc, slot);
	if (!fn || !IsExec((void*)fn)) return -1.f;
	const float v = fn(nc, flow);
	return (v == v && v >= lo && v <= hi) ? v : -1.f;
}
bool EngPlayerInfo(int ent, PlayerInfo* out) {
	if (!out || !g_engine || ent <= 0 || ent > 64) return false;
	if (!IfaceAlive(g_engine)) return false;
	using Fn = bool(__thiscall*)(void*, int, PlayerInfo*);
	auto fn = (Fn)VGet(g_engine, 8);
	if (!fn || !IsExec((void*)fn)) return false;
	return fn(g_engine, ent, out);
}

void RefreshLocalUserId() {
	DWORD now = GetTickCount();
	// EngPlayerInfo is expensive — shotgun fires 8–10 bullet_impact/hurt per shot.
	if (g_localUserId > 0 && g_lastLocalUidRefreshAt && now - g_lastLocalUidRefreshAt < 1000)
		return;
	g_lastLocalUidRefreshAt = now;
	int local = EngLocal();
	if (local <= 0) return;
	PlayerInfo pi{};
	if (EngPlayerInfo(local, &pi) && pi.userid > 0) {
		if (pi.userid != g_localUserId) {
			Log("localUserId %d -> %d (ent=%d name=%.32s)", g_localUserId, pi.userid, local, pi.name);
			g_localUserId = pi.userid;
		}
	}
}
// Source CONTENTS_* + TraceRay/TraceResult POD — see skeeto_trace_types.h
#include "shared/skeeto_trace_types.h"

struct TraceFilterSkip {
	virtual bool ShouldHitEntity(void* ent, int) {
		return ent != skip;
	}
	virtual int GetTraceType() const {
		return 0; // TRACE_EVERYTHING
	}
	void* skip;
};

struct TraceFilterSkip2 {
	virtual bool ShouldHitEntity(void* ent, int) {
		return ent && ent != skip0 && ent != skip1;
	}
	virtual int GetTraceType() const {
		return 0;
	}
	void* skip0;
	void* skip1;
};

// Brush-only traces used by spotlight and other world-geometry consumers.
struct TraceFilterWorldOnly {
	virtual bool ShouldHitEntity(void*, int) {
		return false;
	}
	virtual int GetTraceType() const {
		return 1; // TRACE_WORLD_ONLY
	}
};

bool EngTraceLine(const float* start, const float* end, unsigned mask, void* skip, TraceResultPod* out) {
	if (!g_trace || !start || !end || !out) return false;
	TraceRayPod ray{};
	ray.delta.x = end[0] - start[0];
	ray.delta.y = end[1] - start[1];
	ray.delta.z = end[2] - start[2];
	ray.delta.w = 0.f;
	ray.startOffset.x = ray.startOffset.y = ray.startOffset.z = ray.startOffset.w = 0.f;
	ray.extents.x = ray.extents.y = ray.extents.z = ray.extents.w = 0.f;
	ray.isSwept = (ray.delta.x || ray.delta.y || ray.delta.z);
	ray.isRay = true;
	ray.worldAxisTransform = nullptr;
	ray.start.x = start[0]; ray.start.y = start[1]; ray.start.z = start[2]; ray.start.w = 0.f;
	TraceFilterSkip filter{};
	filter.skip = skip;
	using TraceFn = void(__thiscall*)(void*, const TraceRayPod*, unsigned int, TraceFilterSkip*, void*);
	auto fn = (TraceFn)VGet(g_trace, 5);
	if (!fn || !IsExec((void*)fn)) return false;
	// Oversized out-buffer: undersized CGameTrace poisons the engine on listen hosts.
	alignas(16) unsigned char raw[512]{};
	fn(g_trace, &ray, mask, &filter, raw);
	memcpy(out, raw, sizeof(*out));
	return true;
}

// Phase F wave 3 (spatial voice emit, trace skip/world, pattern scan).
static constexpr int kVmtEngineSoundEmitAtten = 6;

using EngineSoundEmitFn = void(__thiscall*)(void*, void*, int, int, const char*,
	float, float, int, int, const float*, const float*, void*, bool, float, int);

extern bool g_silentSiSoundsPrepared;

int EngEmitLocalSpatialVoice(int entIndex, const char* sample, const float origin[3]) {
	if (!g_silentSiSoundsPrepared || !g_engineSound || !IfaceAlive(g_engineSound)
		|| !sample || !sample[0] || !origin) return -1;
	auto fn = (EngineSoundEmitFn)VGet(g_engineSound, kVmtEngineSoundEmitAtten);
	if (!fn || !IsExec((void*)fn)) return -1;
	SkRcptFilter filter;
	fn(g_engineSound, &filter,
		entIndex,
		6,     // CHAN_STATIC: dedicated channel; CHAN_AUTO can be replaced by entity voice
		sample,
		1.0f,
		0.8f,  // ATTN_NORM: spatial and distance-attenuated, never map-wide
		0,
		100,
		origin, nullptr, nullptr,
		true,
		0.0f,
		-1);
	using GetGuidFn = int(__thiscall*)(void*);
	auto getGuid = (GetGuidFn)VGet(g_engineSound, 14);
	return getGuid && IsExec((void*)getGuid) ? getGuid(g_engineSound) : -1;
}
uintptr_t FindPat(const char* module, const char* pattern) {
	HMODULE h = GetModuleHandleA(module);
	if (!h) return 0;
	auto dos = (PIMAGE_DOS_HEADER)h;
	auto nt = (PIMAGE_NT_HEADERS)((uint8_t*)h + dos->e_lfanew);
	auto base = (uintptr_t)h + nt->OptionalHeader.BaseOfCode;
	auto size = nt->OptionalHeader.SizeOfCode;

	uint8_t bytes[128]; bool wild[128]; int n = 0;
	for (const char* p = pattern; *p && n < 128; ) {
		while (*p == ' ') ++p;
		if (!*p) break;
		if (*p == '?') { bytes[n] = 0; wild[n] = true; p += (p[1] == '?' ? 2 : 1); }
		else { unsigned v = 0; sscanf(p, "%02x", &v); bytes[n] = (uint8_t)v; wild[n] = false; p += 2; }
		++n;
	}
	for (size_t i = 0; i + (size_t)n <= size; ++i) {
		bool ok = true;
		for (int j = 0; j < n; ++j)
			if (!wild[j] && *(uint8_t*)(base + i + j) != bytes[j]) { ok = false; break; }
		if (ok) return base + i;
	}
	return 0;
}

// Same client director object + tempo field that CHudIntensityGraph uses for
// BUILD_UP / SUSTAIN_PEAK / PEAK_FADE / RELAX. Pattern-scan once; never guess from intensity.
// g_dirTempoSlot → skeeto_director_phase_hud.cpp
// DirectorTempoRead → skeeto_director_phase_hud.cpp

int CountPat(const char* module, const char* pattern, uintptr_t* out, int maxOut) {
	HMODULE h = GetModuleHandleA(module);
	if (!h) return 0;
	auto dos = (PIMAGE_DOS_HEADER)h;
	auto nt = (PIMAGE_NT_HEADERS)((uint8_t*)h + dos->e_lfanew);
	auto base = (uintptr_t)h + nt->OptionalHeader.BaseOfCode;
	auto size = nt->OptionalHeader.SizeOfCode;
	uint8_t bytes[128]; bool wild[128]; int n = 0;
	for (const char* p = pattern; *p && n < 128; ) {
		while (*p == ' ') ++p;
		if (!*p) break;
		if (*p == '?') { bytes[n] = 0; wild[n] = true; p += (p[1] == '?' ? 2 : 1); }
		else { unsigned v = 0; sscanf(p, "%02x", &v); bytes[n] = (uint8_t)v; wild[n] = false; p += 2; }
		++n;
	}
	int hits = 0;
	for (size_t i = 0; i + (size_t)n <= size; ++i) {
		bool ok = true;
		for (int j = 0; j < n; ++j)
			if (!wild[j] && *(uint8_t*)(base + i + j) != bytes[j]) { ok = false; break; }
		if (!ok) continue;
		if (hits < maxOut) out[hits] = base + i;
		++hits;
	}
	return hits;
}
bool EngTraceLineSkip2(const float* start, const float* end, unsigned mask,
	void* skip0, void* skip1, TraceResultPod* out) {
	if (!g_trace || !start || !end || !out) return false;
	TraceRayPod ray{};
	ray.delta.x = end[0] - start[0];
	ray.delta.y = end[1] - start[1];
	ray.delta.z = end[2] - start[2];
	ray.delta.w = 0.f;
	ray.startOffset.x = ray.startOffset.y = ray.startOffset.z = ray.startOffset.w = 0.f;
	ray.extents.x = ray.extents.y = ray.extents.z = ray.extents.w = 0.f;
	ray.isSwept = (ray.delta.x || ray.delta.y || ray.delta.z);
	ray.isRay = true;
	ray.worldAxisTransform = nullptr;
	ray.start.x = start[0]; ray.start.y = start[1]; ray.start.z = start[2]; ray.start.w = 0.f;
	TraceFilterSkip2 filter{};
	filter.skip0 = skip0;
	filter.skip1 = skip1;
	using TraceFn = void(__thiscall*)(void*, const TraceRayPod*, unsigned int, TraceFilterSkip2*, void*);
	auto fn = (TraceFn)VGet(g_trace, 5);
	if (!fn || !IsExec((void*)fn)) return false;
	alignas(16) unsigned char raw[512]{};
	fn(g_trace, &ray, mask, &filter, raw);
	memcpy(out, raw, sizeof(*out));
	return true;
}

bool EngTraceLineWorld(const float* start, const float* end, unsigned mask, TraceResultPod* out) {
	if (!g_trace || !start || !end || !out) return false;
	TraceRayPod ray{};
	ray.delta.x = end[0] - start[0];
	ray.delta.y = end[1] - start[1];
	ray.delta.z = end[2] - start[2];
	ray.delta.w = 0.f;
	ray.startOffset.x = ray.startOffset.y = ray.startOffset.z = ray.startOffset.w = 0.f;
	ray.extents.x = ray.extents.y = ray.extents.z = ray.extents.w = 0.f;
	ray.isSwept = (ray.delta.x || ray.delta.y || ray.delta.z);
	ray.isRay = true;
	ray.worldAxisTransform = nullptr;
	ray.start.x = start[0]; ray.start.y = start[1]; ray.start.z = start[2]; ray.start.w = 0.f;
	TraceFilterWorldOnly filter{};
	using TraceFn = void(__thiscall*)(void*, const TraceRayPod*, unsigned int, TraceFilterWorldOnly*, void*);
	auto fn = (TraceFn)VGet(g_trace, 5);
	if (!fn || !IsExec((void*)fn)) return false;
	alignas(16) unsigned char raw[512]{};
	fn(g_trace, &ray, mask, &filter, raw);
	memcpy(out, raw, sizeof(*out));
	return true;
}

bool SkeetoNavTraceLine(const float* from, const float* to, unsigned mask, void* skip, void* out,
	unsigned outBytes) {
	if (!out || outBytes != sizeof(TraceResultPod)) return false;
	TraceResultPod result{};
	if (!EngTraceLine(from, to, mask, skip, &result)) return false;
	memcpy(out, &result, sizeof(result));
	return true;
}

int FindOffset(RecvTable* table, const char* propName) {
	if (!table || !table->props) return -1;
	auto* props = (uint8_t*)table->props;
	for (int i = 0; i < table->nProps; ++i) {
		uint8_t* prop = props + i * 0x3C;
		const char* vn = *(const char**)prop;
		RecvTable* child = *(RecvTable**)(prop + 0x28);
		int off = *(int*)(prop + 0x2C);
		if (vn && !strcmp(vn, propName)) return off;
		if (child) {
			int c = FindOffset(child, propName);
			if (c >= 0) return off + c;
		}
	}
	return -1;
}

// RecvProp layout (MSVC, size 0x3C): m_pVarName@0, m_pDataTable@0x28, m_Offset@0x2C, m_ProxyFn@0x20
uint8_t* FindRecvProp(RecvTable* table, const char* propName) {
	if (!table || !table->props) return nullptr;
	auto* props = (uint8_t*)table->props;
	for (int i = 0; i < table->nProps; ++i) {
		uint8_t* prop = props + i * 0x3C;
		const char* vn = *(const char**)prop;
		RecvTable* child = *(RecvTable**)(prop + 0x28);
		if (vn && !strcmp(vn, propName)) return prop;
		if (child) {
			uint8_t* c = FindRecvProp(child, propName);
			if (c) return c;
		}
	}
	return nullptr;
}
