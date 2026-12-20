#include "view/skeeto_wmodel_scale.h"
#include "menu/pages/skeeto_client_convenience_menu.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "clientux/system/skeeto_script_extras.h"
#include "settings/skeeto_clientux_settings.h"
#include "view/skeeto_skviewmodel.h"
#include "view/skeeto_viewmodel_runtime.h"
#include "shared/skeeto_recv_proxy.h"
#include "shared/skeeto_render_effects.h"
#include "hud/satellite/skeeto_hud.h"

#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <intrin.h>

extern int g_offTeam;
extern int g_offOrigin;
extern int g_offOriginCommon;
extern int g_offModelScale;
extern DWORD g_paintTid;
extern std::atomic_bool g_run;
extern std::atomic_bool g_paintInGame;
extern bool EntReadable(void* e);
extern const char* EntNetClassName(int i);
extern bool IsCommonInfectedClass(const char* name);
extern bool IsWitchClass(const char* name);

enum class WModelScaleKind : unsigned char { None, Si, Common };

static bool WModelScaleIsDedicatedSiClass(const char* name) {
	if (!name || !name[0]) return false;
	static const char* kNames[] = {
		"Tank", "Boomer", "Hunter", "Smoker", "Jockey", "Charger", "Spitter",
		"C_Tank", "C_Boomer", "C_Hunter", "C_Smoker", "C_Jockey", "C_Charger", "C_Spitter",
		"CTank", "CBoomer", "CHunter", "CSmoker", "CJockey", "CCharger", "CSpitter",
	};
	for (const char* n : kNames) {
		if (!_stricmp(name, n)) return true;
	}
	return false;
}

// AI SI / commons / witch: bone Build path. Never TerrorPlayer / ViewModel.
static bool WModelScaleIsBoneClass(const char* cn) {
	if (!cn || !cn[0] || strstr(cn, "ViewModel")) return false;
	if (strstr(cn, "TerrorPlayer") || strstr(cn, "CSPlayer")) return false;
	if (IsWitchClass(cn) || IsCommonInfectedClass(cn)) return true;
	return WModelScaleIsDedicatedSiClass(cn);
}

static WModelScaleKind WModelScaleClassify(int idx, void* ent) {
	const char* cn = EntNetClassName(idx);
	if (!cn || !cn[0]) return WModelScaleKind::None;
	if (strstr(cn, "ViewModel")) return WModelScaleKind::None;
	if (IsWitchClass(cn)) return WModelScaleKind::Si;
	if (IsCommonInfectedClass(cn)) return WModelScaleKind::Common;
	if (WModelScaleIsDedicatedSiClass(cn)) return WModelScaleKind::Si;
	// Player SI only (team 3). Survivors are intentionally unsupported.
	if (!ClientUxIsPlayerPawnClass(cn)) return WModelScaleKind::None;
	if (g_offTeam < 0 || g_offTeam > 0x4000) return WModelScaleKind::None;
	int team = 0;
	if (!EntRead(ent, g_offTeam, &team)) return WModelScaleKind::None;
	if (team == 3) return WModelScaleKind::Si;
	return WModelScaleKind::None;
}

static float WModelScaleForKind(WModelScaleKind kind) {
	switch (kind) {
	case WModelScaleKind::Si: return g_optWModelScaleSi;
	case WModelScaleKind::Common: return g_optWModelScaleCommon;
	default: return 1.f;
	}
}

// SI/common only. No survivor scale, no collision writes.
 // - AI SI / commons / witch: BuildTransformations bone scale, field forced to 1
 //   (avoids custom-model field stretch; never hooks TerrorPlayer/ViewModel).
 // - Player SI (TerrorPlayer team 3): field + RecvProxy only.
static constexpr int kWmsMaxProps = 12;
static constexpr int kWmsBuildVmt = 175;
static constexpr int kWmsMaxBuildHooks = 16;
using WModelBuildFn = void(__thiscall*)(void*, void*, void*, void*, const float*, int, void*);

struct WmsScaleProp {
	uint8_t* prop = nullptr;
	RecvVarProxyFn original = nullptr;
};
struct WmsBuildHook {
	void** slot = nullptr;
	WModelBuildFn original = nullptr;
};
static WmsScaleProp g_wmsProps[kWmsMaxProps];
static int g_wmsPropN = 0;
static bool g_wmsProxyFailed = false;
static bool g_wmsProxyArmed = false;
static WmsBuildHook g_wmsBuildHooks[kWmsMaxBuildHooks];
static int g_wmsBuildHookN = 0;
static bool g_wmsBuildFailed = false;
static bool g_wmsWasActive = false;
static bool g_wmsHadNonDefault = false;
static bool g_wmsNeedCommonRestore = false;
static int g_wmsCommonCursor = 1;
static bool g_wmsLoggedOnce = false;
static float g_wmsDesiredScale[2048];
static uint8_t g_wmsManaged[2048]; // 0 none, 1 field (player SI), 2 bone (AI SI/common)

static void WModelScaleClearManaged() {
	memset(g_wmsManaged, 0, sizeof(g_wmsManaged));
	for (int i = 0; i < 2048; ++i) g_wmsDesiredScale[i] = 1.f;
}

static void HookedModelScaleProxy(const void* data, void* entity, void* out) {
	const auto* value = static_cast<const RecvProxyDataPod*>(data);
	RecvVarProxyFn original = nullptr;
	for (int i = 0; i < g_wmsPropN; ++i) {
		if (g_wmsProps[i].prop == value->recvProp) {
			original = g_wmsProps[i].original;
			break;
		}
	}
	if (!original) {
		skmem::NoteFault((uintptr_t)_ReturnAddress());
		return;
	}
	original(data, entity, out);
	if (!g_wmsProxyArmed || !g_optWModelScale) return;
	const int id = value->objectId;
	if (id < 1 || id >= 2048 || !g_wmsManaged[id]) return;
	if (g_wmsManaged[id] == 2) {
		*static_cast<float*>(out) = 1.f;
		return;
	}
	const float want = g_wmsDesiredScale[id];
	if (!(want == want)) return;
	*static_cast<float*>(out) = want;
}

static bool WModelScaleHookProp(uint8_t* prop) {
	if (!prop || g_wmsPropN >= kWmsMaxProps) return false;
	for (int i = 0; i < g_wmsPropN; ++i)
		if (g_wmsProps[i].prop == prop) return true;
	auto* slot = reinterpret_cast<RecvVarProxyFn*>(prop + 0x20);
	if (!IsExec((void*)*slot)) return false;
	if (*slot == &HookedModelScaleProxy) return true;
	g_wmsProps[g_wmsPropN].prop = prop;
	g_wmsProps[g_wmsPropN].original = *slot;
	*slot = &HookedModelScaleProxy;
	++g_wmsPropN;
	return true;
}

static void WModelScaleEnsureProxies() {
	if (g_wmsProxyFailed || g_wmsPropN > 0) return;
	void* bc = GetIface("client.dll", "VClient016");
	if (!bc) { g_wmsProxyFailed = true; return; }
	using Fn = ClientClass*(__thiscall*)(void*);
	auto getList = (Fn)VGet(bc, 7);
	if (!getList || !IsExec((void*)getList)) { g_wmsProxyFailed = true; return; }
	int hooked = 0;
	for (auto* cc = getList(bc); cc; cc = cc->next) {
		if (!cc->name || !cc->table) continue;
		if (strstr(cc->name, "ViewModel")) continue;
		const bool want = !strcmp(cc->name, "CTerrorPlayer") || !strcmp(cc->name, "C_TerrorPlayer")
			|| !strcmp(cc->name, "Infected") || !strcmp(cc->name, "C_Infected")
			|| !strcmp(cc->name, "Witch") || !strcmp(cc->name, "C_Witch")
			|| WModelScaleIsDedicatedSiClass(cc->name);
		if (!want) continue;
		uint8_t* prop = FindRecvProp(cc->table, "m_flModelScale");
		if (!prop) continue;
		if (WModelScaleHookProp(prop)) ++hooked;
	}
	if (!hooked) g_wmsProxyFailed = true;
	else Log("wmodel_scale: hooked m_flModelScale recv on %d props", g_wmsPropN);
}

static void WModelScaleRemoveProxies() {
	g_wmsProxyArmed = false;
	for (int i = 0; i < g_wmsPropN; ++i) {
		auto* slot = reinterpret_cast<RecvVarProxyFn*>(g_wmsProps[i].prop + 0x20);
		if (*slot == &HookedModelScaleProxy)
			*slot = g_wmsProps[i].original;
		g_wmsProps[i] = {};
	}
	g_wmsPropN = 0;
}

static void __fastcall Hooked_WModelBuild(void* self, void* edx, void* header,
	void* positions, void* rotations, const float* root, int mask, void* computed);

static WModelBuildFn WModelScaleFindBuildOriginal(void* self) {
	void** table = nullptr;
	if (self && EntRead(self, 0, &table) && table) {
		void** slot = table + kWmsBuildVmt;
		for (int i = 0; i < g_wmsBuildHookN; ++i) {
			if (g_wmsBuildHooks[i].slot == slot && g_wmsBuildHooks[i].original)
				return g_wmsBuildHooks[i].original;
		}
	}
	// Slot list drift: only reuse an upstream that still has our hook installed.
	for (int i = 0; i < g_wmsBuildHookN; ++i) {
		if (!g_wmsBuildHooks[i].slot || !g_wmsBuildHooks[i].original) continue;
		void* cur = nullptr;
		if (skmem::Copy(&cur, g_wmsBuildHooks[i].slot, sizeof(cur))
			&& cur == (void*)&Hooked_WModelBuild)
			return g_wmsBuildHooks[i].original;
	}
	// Last resort only when every installed original is the same function.
	if (g_wmsBuildHookN > 0 && g_wmsBuildHooks[0].original) {
		WModelBuildFn shared = g_wmsBuildHooks[0].original;
		for (int i = 1; i < g_wmsBuildHookN; ++i) {
			if (g_wmsBuildHooks[i].original != shared)
				return nullptr;
		}
		return shared;
	}
	return nullptr;
}

// Build hot path: resolve index without IsExec/VirtualQuery. Entity already entered
// BuildTransformations, so trust vtable[2] GetRefEHandle and confirm via EntGet.
static int WModelScaleIndexOf(void* ent) {
	if (!ent) return -1;
	void** vt = nullptr;
	if (!EntRead(ent, 0, &vt) || !vt) return -1;
	using Fn = const unsigned long*(__thiscall*)(void*);
	auto fn = (Fn)vt[2];
	if (!fn) return -1;
	const unsigned long* ph = nullptr;
	__try { ph = fn(ent); }
	__except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
	if (!ph) return -1;
	unsigned long handle = 0;
	if (!skmem::Copy(&handle, ph, sizeof(handle))) return -1;
	const int idx = (int)(handle & 0xFFF);
	if (idx >= 1 && idx < 2048 && EntGet(idx) == ent)
		return idx;
	return -1;
}

static void __fastcall Hooked_WModelBuild(void* self, void*, void* header,
	void* positions, void* rotations, const float* root, int mask, void* computed) {
	WModelBuildFn original = WModelScaleFindBuildOriginal(self);
	if (!original) {
		skmem::NoteFault((uintptr_t)_ReturnAddress());
		return;
	}
	const bool featureOn = g_optWModelScale && g_wmsWasActive;
	const int idx = featureOn ? WModelScaleIndexOf(self) : -1;
	float want = 1.f;
	bool bone = false;
	if (idx >= 1 && idx < 2048 && g_wmsManaged[idx] == 2) {
		want = g_wmsDesiredScale[idx];
		bone = std::fabs(want - 1.f) > 0.0001f && (want == want);
	}
	// Keep field at 1 so engine Build does not stack with our post-build bone scale.
	if (bone && g_offModelScale >= 0 && g_offModelScale <= 0x2000)
		EntWrite(self, g_offModelScale, 1.f);
	original(self, header, positions, rotations, root, mask, computed);
	if (!bone) return;

	void* raw = nullptr;
	float (*matrices)[3][4] = nullptr;
	unsigned* flags = nullptr;
	int count = 0;
	if (!EntRead(header, 0, &raw) || !EntRead(raw, 0x9c, &count) || count <= 0 || count > 128
		|| !EntRead(header, 0x2c, &flags) || !EntRead(self, 0x6c0, &matrices))
		return;
	float bones[128][3][4];
	unsigned boneFlags[128];
	if (!skmem::Copy(bones, matrices, count * sizeof(bones[0]))
		|| !skmem::Copy(boneFlags, flags, count * sizeof(boneFlags[0])))
		return;
	float origin[3]{};
	const char* cn = EntNetClassName(idx);
	const bool useCommonOrigin = cn && (IsWitchClass(cn) || IsCommonInfectedClass(cn))
		&& g_offOriginCommon >= 0 && g_offOriginCommon <= 0x4000;
	const int useOff = useCommonOrigin ? g_offOriginCommon : g_offOrigin;
	if (useOff < 0 || useOff > 0x4000 || !EntReadBlock(self, useOff, origin, sizeof(origin)))
		return;
	skviewmodel::Vec pivot{origin[0], origin[1], origin[2]};
	ViewModelScaleBones(bones, boneFlags, count, mask, pivot, want);
	skmem::Copy(matrices, bones, count * sizeof(bones[0]));
}

static bool WModelScaleInstallBuildForEntity(void* ent, const char* cn) {
	if (!ent || g_wmsBuildFailed || !WModelScaleIsBoneClass(cn)) return false;
	void** table = nullptr;
	if (!EntRead(ent, 0, &table) || !table) return false;
	void** slot = table + kWmsBuildVmt;
	if (ViewModelConflictsWithBuildSlot(slot, kWmsBuildVmt)) return false;
	for (int i = 0; i < g_wmsBuildHookN; ++i)
		if (g_wmsBuildHooks[i].slot == slot) return true;
	if (g_wmsBuildHookN >= kWmsMaxBuildHooks) {
		g_wmsBuildFailed = true;
		return false;
	}
	void* upstream = nullptr;
	if (!skmem::Copy(&upstream, slot, sizeof(upstream)) || !IsExec(upstream)) return false;
	if (ViewModelUpstreamIsBuildHook(upstream)) return false;
	if (!VtProtectWrite(slot, (void*)&Hooked_WModelBuild, nullptr)) {
		g_wmsBuildFailed = true;
		return false;
	}
	g_wmsBuildHooks[g_wmsBuildHookN].slot = slot;
	g_wmsBuildHooks[g_wmsBuildHookN].original = (WModelBuildFn)upstream;
	++g_wmsBuildHookN;
	Log("wmodel_scale: hooked Build slot=%d hooks=%d class=%s", kWmsBuildVmt, g_wmsBuildHookN, cn);
	return true;
}

static void WModelScaleRemoveBuildHooks() {
	for (int i = 0; i < g_wmsBuildHookN; ++i) {
		void** slot = g_wmsBuildHooks[i].slot;
		if (!slot) continue;
		void* current = nullptr;
		if (skmem::Copy(&current, slot, sizeof(current)) && current == (void*)&Hooked_WModelBuild)
			VtProtectWrite(slot, (void*)g_wmsBuildHooks[i].original, nullptr);
		g_wmsBuildHooks[i] = {};
	}
	g_wmsBuildHookN = 0;
	g_wmsBuildFailed = false;
}

static void WModelScaleWriteClientScale(void* ent, float scale) {
	if (!ent || g_offModelScale < 0 || g_offModelScale > 0x2000) return;
	float cur = 0.f;
	if (EntRead(ent, g_offModelScale, &cur) && std::fabs(cur - scale) < 0.0001f) return;
	EntWrite(ent, g_offModelScale, scale);
}

static void WModelScaleClearSlot(int idx) {
	if (idx < 1 || idx >= 2048 || !g_wmsManaged[idx]) return;
	void* ent = EntGet(idx);
	if (ent && EntReadable(ent))
		WModelScaleWriteClientScale(ent, 1.f);
	g_wmsManaged[idx] = 0;
	g_wmsDesiredScale[idx] = 1.f;
}

static void WModelScaleApplyOne(int idx, bool restore) {
	void* ent = EntGet(idx);
	if (!ent || !EntReadable(ent)) {
		if (idx > 0 && idx < 2048) {
			g_wmsManaged[idx] = 0;
			g_wmsDesiredScale[idx] = 1.f;
		}
		return;
	}
	const char* cn = EntNetClassName(idx);
	const WModelScaleKind kind = WModelScaleClassify(idx, ent);
	if (kind == WModelScaleKind::None) {
		// Slot reused as survivor/other: force field back so sticky SI scale cannot linger.
		WModelScaleClearSlot(idx);
		return;
	}
	const float scale = restore ? 1.f : WModelScaleClamp(WModelScaleForKind(kind));
	if (!restore && std::fabs(scale - 1.f) < 0.0001f && kind == WModelScaleKind::Common && !g_wmsNeedCommonRestore)
		return;

	const bool bones = WModelScaleIsBoneClass(cn);
	if (idx > 0 && idx < 2048) {
		g_wmsDesiredScale[idx] = scale;
		g_wmsManaged[idx] = restore ? 0 : (bones ? 2 : 1);
	}
	if (bones) {
		WModelScaleWriteClientScale(ent, 1.f);
		if (!restore && std::fabs(scale - 1.f) > 0.0001f)
			WModelScaleInstallBuildForEntity(ent, cn);
	} else {
		WModelScaleWriteClientScale(ent, scale);
	}
}

static void WModelScaleRestorePass() {
	// Restore by historical managed slots first — Classify may already be survivor/None.
	for (int i = 1; i < 2048; ++i)
		WModelScaleClearSlot(i);
	g_wmsCommonCursor = 1;
	g_wmsNeedCommonRestore = false;
	WModelScaleClearManaged();
	WModelScaleRemoveBuildHooks();
}

void WModelScaleGamePump() {
	if (g_paintTid && GetCurrentThreadId() != g_paintTid) return;
	const bool features = g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
	const bool inGame = g_paintInGame.load(std::memory_order_relaxed);
	const bool wanted = g_optWModelScale && features && inGame;

	if (!wanted) {
		if (g_wmsWasActive) {
			g_wmsProxyArmed = false;
			WModelScaleRestorePass();
			g_wmsWasActive = false;
			g_wmsHadNonDefault = false;
		}
		return;
	}
	if (g_offModelScale < 0 || g_offModelScale > 0x2000) return;

	WModelScaleEnsureProxies();
	g_wmsProxyArmed = (g_wmsPropN > 0);
	g_wmsWasActive = true;

	if (!g_wmsLoggedOnce) {
		g_wmsLoggedOnce = true;
		Log("wmodel_scale: si/common bone+field props=%d builds=%d si=%.2f common=%.2f",
			g_wmsPropN, g_wmsBuildHookN, g_optWModelScaleSi, g_optWModelScaleCommon);
	}

	const bool siActive = std::fabs(g_optWModelScaleSi - 1.f) > 0.0001f;
	const bool commonActive = std::fabs(g_optWModelScaleCommon - 1.f) > 0.0001f;
	if (!siActive && !commonActive) {
		if (g_wmsHadNonDefault || g_wmsNeedCommonRestore) {
			WModelScaleRestorePass();
			g_wmsHadNonDefault = false;
		}
		return;
	}
	g_wmsHadNonDefault = true;

	// Player SI occupy 1..64; AI SI / commons are usually higher.
	if (siActive) {
		for (int i = 1; i <= 64; ++i)
			WModelScaleApplyOne(i, false);
	} else {
		for (int i = 1; i <= 64; ++i)
			WModelScaleClearSlot(i);
	}

	const bool scanHigh = commonActive || g_wmsNeedCommonRestore || siActive;
	if (scanHigh) {
		const int highest = EntHighestIndex();
		const int maxIdx = (highest > 64 && highest < 2048) ? highest : 64;
		constexpr int kBudget = 256;
		int scanned = 0;
		int i = g_wmsCommonCursor;
		if (i < 65) i = 65;
		while (scanned < kBudget && maxIdx >= 65) {
			if (i > maxIdx) i = 65;
			WModelScaleApplyOne(i, false);
			++i;
			++scanned;
			if (i > maxIdx) {
				i = 65;
				if (g_wmsNeedCommonRestore && !commonActive)
					g_wmsNeedCommonRestore = false;
				break;
			}
		}
		g_wmsCommonCursor = i;
	}
	if (commonActive) g_wmsNeedCommonRestore = true;
}
