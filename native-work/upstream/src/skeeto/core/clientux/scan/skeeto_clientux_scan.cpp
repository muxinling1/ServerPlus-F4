#include "clientux/scan/skeeto_clientux_scan.h"
#include "shared/skeeto_animation_clock.h"
#include "clientux/scan/skeeto_outline_slots.h"
#include "clientux/scan/skeeto_clientux_scan_externs.h"

#include "clientux/scan/skeeto_acid_outline.h"
#include "clientux/scan/skeeto_clientux_scan_kinds.h"
#include "bus/skeeto_host.h"
#include "clientux/system/skeeto_laser_round.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_recv_proxy.h"
#include "shared/skeeto_render_effects.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "settings/skeeto_scan_outline_settings.h"

#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstring>

static constexpr int kEngWorldToScreenMatrix = 37;

extern void* g_engine;
extern int g_offTeam;
extern int g_offLifeState;
extern int g_offZombieClass;
extern int g_offHealth;
extern int g_offIsGhost;
extern int g_offIsIncapacitated;
extern int g_offEffects;
extern int g_offOwnerEntity;
extern int g_offModelIndex;
extern int g_offOrigin;
extern int g_offViewOffset;
extern bool g_hudPostMissionQuiet;
extern std::atomic<unsigned> g_campaignMapEpoch;
extern std::atomic_bool g_campaignRoundReset;


// Campaign outline ownership begin
// Game/Paint only. No retained entity pointer: restore resolves the complete
// handle (including serial). Each field is restored only while still ours.
using CampaignSetGlowTypeFn = void(__thiscall*)(void*, int);
static CampaignSetGlowTypeFn g_campaignSetGlowType = nullptr;
static RecvVarProxyFn g_campaignGlowColorProxy = nullptr;
static int g_campaignGlowOffset = -1, g_campaignGlowTypeOffset = -1;
static int g_campaignOwnedCount = 0;

void CampaignOutlineWriteColor(void* entity, int color) {
	// Native RecvProxy also refreshes CGlowProperty's normalized RGB cache.
	// Writing only m_glowColorOverride leaves that cache black/stale.
	RecvProxyDataPod value{}; value.valueInt = color;
	g_campaignGlowColorProxy(&value, (uint8_t*)entity + g_campaignGlowOffset,
		(uint8_t*)entity + g_campaignGlowTypeOffset + 12);
}

void CampaignOutlineRestore(CampaignOutlineSlot& slot) {
	if (!slot.handle) return;
	void* entity = EntFromHandleStrict(slot.handle);
	int current[4]{};
	if (entity && EntReadBlock(entity, g_campaignGlowTypeOffset, current, sizeof(current))) {
		for (int i = 1; i < 3; ++i)
			if (current[i] == slot.written[i]) EntWrite(entity, g_campaignGlowTypeOffset + i * 4, slot.before[i]);
		if (current[3] == slot.written[3]) CampaignOutlineWriteColor(entity, slot.before[3]);
		if (current[0] == slot.written[0])
			g_campaignSetGlowType((uint8_t*)entity + g_campaignGlowOffset, slot.before[0]);
	}
	slot = {}; --g_campaignOwnedCount;
}

bool CampaignOutlineAcquire(CampaignOutlineSlot& slot, void* entity,
	int handle, int kind, int color, int range) {
	int before[4]{};
	if (!EntReadBlock(entity, g_campaignGlowTypeOffset, before, sizeof(before)) || before[0] != 0)
		return false; // Do not replace a server/another plugin's existing glow.
	slot = {}; slot.handle = handle; slot.kind = kind; ++g_campaignOwnedCount;
	memcpy(slot.before, before, sizeof(before));
	slot.written[0] = 3; slot.written[1] = range; slot.written[2] = 0; slot.written[3] = color;
	for (int i = 1; i < 3; ++i) {
		if (!EntWrite(entity, g_campaignGlowTypeOffset + i * 4, slot.written[i])) {
			CampaignOutlineRestore(slot); return false;
		}
	}
	CampaignOutlineWriteColor(entity, color);
	g_campaignSetGlowType((uint8_t*)entity + g_campaignGlowOffset, slot.written[0]);
	return true;
}
// Campaign outline ownership end

static constexpr int kCampaignLaserCap = 8;
static constexpr int kCampaignBossOutlineRange = 32767; // Tank/Witch/laser: no client distance gate; glow field still needs a map-scale range
static int g_campaignLaserModelKey = -1;
static OutlineSlots<CampaignOutlineSlot> g_campaignCars, g_campaignWitches, g_campaignLasers;
static OutlineSlots<CampaignOutlineSlot, 32> g_campaignTanks; // Tank bodies are player entities.
static constexpr int kSupplyScanGlowRange = 8192;
struct SupplyScanSlot { CampaignOutlineSlot glow; DWORD offAt = 0; float dist2 = 0.f; uint8_t group = 0; };
static SupplyScanSlot g_supplyScanSlots[kSupplyScanSlotMax];
static int g_supplyScanOwned = 0;
static DWORD g_supplyScanGridStart = 0;
static DWORD g_supplyScanPulseAt = 0, g_supplyScanReadyAt = 0, g_supplyScanNextAt = 0;
static int g_supplyScanCursor = 33;
static bool g_supplyScanCovering = false;
static int g_supplyScanCoverLeft = 0;
static unsigned g_supplyScanClassEpoch = 0;
static ClientClass* g_supplyScanCc[40]{};
static uint8_t g_supplyScanCcGroup[40]{};
static int g_supplyScanCcWeaponOwnerOff[40]{}; // per-class m_hOwner, -1 if absent
static int g_supplyScanCcN = 0;
static int g_supplyScanSpawnWeaponOff = -1;
static ClientClass* g_campaignCarClass = nullptr;
static ClientClass* g_campaignWitchClass = nullptr;
static int g_campaignOriginOffset = -1;
static int g_campaignTankGlowOffset = -1;
static int g_campaignWitchRagdollOffset = -1;
static bool g_campaignOutlineResolved = false;
static DWORD g_campaignNextAt = 0;
static unsigned g_campaignSeenEpoch = 0;
static int g_campaignDiscoverCursor = 33;

static constexpr int kInteractScanKind = 7;
static DWORD g_interactScanGridStart = 0;
static DWORD g_interactScanPulseAt = 0, g_interactScanReadyAt = 0, g_interactScanNextAt = 0;
static int g_interactScanCursor = 33;
static bool g_interactScanCovering = false;
static int g_interactScanCoverLeft = 0;
static unsigned g_interactScanClassEpoch = 0;
static ClientClass* g_interactScanCc[16]{};
static int g_interactScanCcN = 0;
struct InteractScanSlot { CampaignOutlineSlot glow; DWORD offAt = 0; };
static OutlineSlots<InteractScanSlot> g_interactScanSlots;

int CampaignOutlineHandle(void* entity) {
	using GetRef = const unsigned long*(__thiscall*)(void*);
	auto fn = (GetRef)VGet(entity, 2);
	int handle = 0;
	if (!fn || !IsExec((void*)fn) || !skmem::Copy(&handle, fn(entity), sizeof(handle))) return 0;
	return handle != -1 && EntFromHandle(handle) == entity ? handle : 0;
}

static void SupplyScanDropSlot(SupplyScanSlot& slot, bool restore) {
	if (!slot.glow.handle) return;
	if (restore) CampaignOutlineRestore(slot.glow);
	else { slot.glow = {}; --g_campaignOwnedCount; }
	slot.offAt = 0;
	slot.dist2 = 0.f;
	slot.group = 0;
	if (g_supplyScanOwned > 0) --g_supplyScanOwned;
}

static void SupplyScanClear(bool restore) {
	for (auto& slot : g_supplyScanSlots) SupplyScanDropSlot(slot, restore);
	g_supplyScanPulseAt = 0;
	g_supplyScanArm = false;
	g_supplyScanRelease = false;
	g_supplyScanOwned = 0;
	g_supplyScanCovering = false;
	g_supplyScanCoverLeft = 0;
}

static void InteractScanClear(bool restore);

static void CampaignOutlineClearGroups(bool restore) {
	auto drop = [restore](CampaignOutlineSlot& slot) {
		if (restore) CampaignOutlineRestore(slot); else CampaignOutlineForgetSlot(slot);
		return true;
	};
	g_campaignCars.RemoveIf(drop);
	g_campaignWitches.RemoveIf(drop);
	g_campaignTanks.RemoveIf(drop);
	g_campaignLasers.RemoveIf(drop);
}

static void CampaignOutlineClear(bool restore) {
	CampaignOutlineClearGroups(restore);
	SupplyScanClear(restore);
	InteractScanClear(restore);
	AlarmCarGlowClear(restore);
	g_campaignOwnedCount = 0;
}

bool CampaignOutlineResolve() {
	if (g_campaignOutlineResolved) return !g_campaignOutlineRejected;
	g_campaignOutlineResolved = true;
	void* client = GetIface("client.dll", "VClient016");
	if (!client) { g_campaignOutlineRejected = true; return false; }
	using GetClasses = ClientClass*(__thiscall*)(void*);
	for (auto* cc = ((GetClasses)VGet(client, 7))(client); cc; cc = cc->next) {
		if (!cc->name || !cc->table) continue;
		if (!strcmp(cc->name, "CPhysicsProp")) {
			g_campaignCarClass = cc;
			g_campaignTankGlowOffset = FindOffset(cc->table, "m_hasTankGlow");
		}
		if (!strcmp(cc->name, "Witch")) {
			g_campaignWitchClass = cc;
			g_campaignWitchRagdollOffset = FindOffset(cc->table, "m_bClientSideRagdoll");
		}
		if (!strcmp(cc->name, "CBaseEntity")) {
			g_campaignOriginOffset = FindOffset(cc->table, "m_vecOrigin");
			g_campaignGlowOffset = FindOffset(cc->table, "m_Glow");
			g_campaignGlowTypeOffset = FindOffset(cc->table, "m_iGlowType");
			const bool layout = g_campaignGlowTypeOffset == g_campaignGlowOffset + 4
				&& FindOffset(cc->table, "m_nGlowRange") == g_campaignGlowTypeOffset + 4
				&& FindOffset(cc->table, "m_nGlowRangeMin") == g_campaignGlowTypeOffset + 8
				&& FindOffset(cc->table, "m_glowColorOverride") == g_campaignGlowTypeOffset + 12;
			if (!layout) g_campaignOutlineRejected = true;
		}
	}
	// Verified current x86 client.dll SHA256 c0a8e1e88f7312db11bcfd4b0ec574d224a34b2d9a615d6088b28335eeb4af1f:
	// 10109a20 SetGlowType registers/removes CGlowProperty; 101094d0 type 2
	// uses native LOS (100150d0 -> 10012d30), type 3 unconditionally enables.
	// 101098a0 color RecvProxy writes +10 and refreshes +18/+1c/+20 RGB;
	// validate its exact native body instead of calling a foreign proxy chain.
	uintptr_t hits[2]{};
	if (CountPat("client.dll", "55 8B EC 8B 45 08 8B 48 04 8B 45 0C 8B 55 10 F3 0F 10 05 ?? ?? ?? ?? 89 0A 0F B6 48 10", hits, 2) == 1)
		g_campaignGlowColorProxy = (RecvVarProxyFn)hits[0];
	if (CountPat("client.dll", "55 8B EC 53 8B 5D 08 56 57 8B F9 39 5F 04 8D 77 04 74 0D 8B 46 FC 8B 10 8D 4E FC 56 FF D2", hits, 2) == 1)
		g_campaignSetGlowType = (CampaignSetGlowTypeFn)hits[0];
	g_campaignOutlineRejected = g_campaignOutlineRejected || !g_campaignSetGlowType || !g_campaignGlowColorProxy
		|| g_campaignOriginOffset < 0 || g_campaignGlowOffset < 0 || !g_campaignCarClass || !g_campaignWitchClass
		|| g_campaignTankGlowOffset < 0 || g_campaignWitchRagdollOffset < 0;
	Log("campaign outline: native=%p glow=%d type=%d ready=%d",
		g_campaignSetGlowType, g_campaignGlowOffset, g_campaignGlowTypeOffset,
		!g_campaignOutlineRejected);
	return !g_campaignOutlineRejected;
}

static bool CampaignOutlineWitchAlive(void* entity) {
	uint8_t ragdoll = 0;
	return EntRead(entity, g_campaignWitchRagdollOffset, &ragdoll) && !ragdoll;
}

static bool CampaignOutlineTankProp(void* entity) {
	// Same client flag vanilla uses to outline props a Tank can punch.
	// Model names are not the rule: ordinary cars and non-vehicle props qualify.
	uint8_t glow = 0;
	return EntRead(entity, g_campaignTankGlowOffset, &glow) && glow != 0;
}

static bool CampaignOutlineLaserSight(void* entity) {
	// World pickup only: stock model, still drawable, not held. Mounted sights are another entity.
	if (g_campaignLaserModelKey <= 0) return false;
	short model = 0;
	int effects = 0;
	unsigned owner = 0;
	if (!EntRead(entity, g_offModelIndex, &model)
		|| !EntRead(entity, g_offEffects, &effects)
		|| !EntRead(entity, g_offOwnerEntity, &owner))
		return false;
	if ((effects & kEfNoDraw) || (owner != 0 && owner != ~0u)) return false;
	return (model & 0xffff) == g_campaignLaserModelKey;
}

static void InteractScanClear(bool restore) {
	g_interactScanSlots.RemoveIf([restore](InteractScanSlot& slot) {
		if (restore) CampaignOutlineRestore(slot.glow); else CampaignOutlineForgetSlot(slot.glow);
		return true;
	});
	g_interactScanPulseAt = 0;
	g_interactScanArm = false;
	g_interactScanRelease = false;
	g_interactScanCovering = false;
	g_interactScanCoverLeft = 0;
}

static void InteractScanBindClasses() {
	const unsigned epoch = g_campaignMapEpoch.load(std::memory_order_relaxed);
	if (g_interactScanClassEpoch == epoch) return;
	g_interactScanClassEpoch = epoch;
	g_interactScanCcN = 0;
	void* client = GetIface("client.dll", "VClient016");
	if (!client) return;
	using GetClasses = ClientClass*(__thiscall*)(void*);
	auto fn = (GetClasses)VGet(client, 7);
	if (!fn || !IsExec((void*)fn)) return;
	static const char* kNames[] = {
		"CBaseButton", "CScriptBaseButton", "CButtonTimed",
		"CBaseDoor", "CPropDoorRotating", "CPropDoorRotatingCheckpoint",
		"CDynamicProp", "CPhysicsProp", "CBreakableProp",
	};
	for (auto* cc = fn(client); cc && g_interactScanCcN < (int)_countof(g_interactScanCc); cc = cc->next) {
		if (!cc->name) continue;
		for (const char* name : kNames) {
			if (!strcmp(cc->name, name)) {
				g_interactScanCc[g_interactScanCcN++] = cc;
				break;
			}
		}
	}
}

static bool InteractScanIsClass(ClientClass* cc) {
	for (int i = 0; i < g_interactScanCcN; ++i)
		if (g_interactScanCc[i] == cc) return true;
	return false;
}

static void SupplyScanDrawGrid(void* local, DWORD now, DWORD pulseAt, int radius);

void InteractScanPump() {
	// Paint only. Closed/idle are O(1). Pulse reuses CampaignOutline glow ownership.
	// Sound/FX share Supply Scan toggles and the same scan.wav / sweep drawer.
	if (!g_optInteractScan) {
		if (g_interactScanSlots.Size()) InteractScanClear(true);
		else { g_interactScanPulseAt = 0; g_interactScanArm = false; g_interactScanRelease = false; }
		return;
	}
	if (!g_interactScanRelease && !g_interactScanArm && !g_interactScanPulseAt && !g_interactScanSlots.Size())
		return;
	if (g_interactScanRelease) { InteractScanClear(true); return; }
	if (!g_engine || !EngInGame() || EngDrawingLoading() || !SkeetoFeaturesOn()) {
		if (g_interactScanSlots.Size()) InteractScanClear(false);
		else g_interactScanPulseAt = 0;
		return;
	}
	void* local = EntGet(EngLocal());
	int team = 0; uint8_t life = 1;
	if (!EntRead(local, g_offTeam, &team) || team != 2
		|| !EntRead(local, g_offLifeState, &life) || life != 0) {
		if (g_interactScanSlots.Size()) InteractScanClear(true);
		else { g_interactScanPulseAt = 0; g_interactScanArm = false; }
		return;
	}
	const DWORD now = GetTickCount();
	if (g_interactScanArm) {
		g_interactScanArm = false;
		if (!g_interactScanReadyAt || (LONG)(now - g_interactScanReadyAt) >= 0) {
			if (g_interactScanSlots.Size() || g_interactScanPulseAt)
				InteractScanClear(true);
			g_interactScanPulseAt = now;
			g_interactScanGridStart = SkeetoAnimationMs();
			g_interactScanReadyAt = now + 750;
			g_interactScanCursor = 33;
			g_interactScanCovering = false;
			g_interactScanCoverLeft = 0;
			if (g_optSupplyScanSound)
				EngEmitLocalSfxBus("skeeto/scan/scan.wav", 1.f, SfxEmitBus::ClientUx);
		}
	}
	if (g_optSupplyScanFx && g_interactScanPulseAt)
		SupplyScanDrawGrid(local, SkeetoAnimationMs(), g_interactScanGridStart, g_interactScanRadius);
	if (!g_interactScanPulseAt && !g_interactScanSlots.Size()) return;
	if (g_interactScanNextAt && (LONG)(now - g_interactScanNextAt) < 0) return;
	g_interactScanNextAt = now + 50;
	if (!CampaignOutlineResolve()) return;
	const int color = (int)AcidOutlineColorRgb(g_interactScanColor);
	const int radius = g_interactScanRadius;
	const float radius2 = (float)radius * (float)radius;
	const DWORD holdMs = (DWORD)g_interactScanHoldSec * 1000u;
	g_interactScanSlots.RemoveIf([&](InteractScanSlot& slot) {
		void* entity = EntFromHandleStrict(slot.glow.handle);
		int current[4]{};
		if (!entity || (LONG)(now - slot.offAt) >= 0
			|| !EntReadBlock(entity, g_campaignGlowTypeOffset, current, sizeof(current))) {
			CampaignOutlineRestore(slot.glow);
			return true;
		}
		const bool stillOurs = current[3] == slot.glow.written[3] || current[0] == slot.glow.written[0];
		const bool released = current[0] == slot.glow.before[0] && current[3] == slot.glow.before[3];
		if (!stillOurs && !released) { CampaignOutlineRestore(slot.glow); return true; }
		if (current[1] != radius)
			EntWrite(entity, g_campaignGlowTypeOffset + 4, radius);
		if (current[2] != 0)
			EntWrite(entity, g_campaignGlowTypeOffset + 8, 0);
		if (current[3] != color)
			CampaignOutlineWriteColor(entity, color);
		if (current[0] != 3 && g_campaignSetGlowType)
			g_campaignSetGlowType((uint8_t*)entity + g_campaignGlowOffset, 3);
		slot.glow.written[0] = 3;
		slot.glow.written[1] = radius;
		slot.glow.written[2] = 0;
		slot.glow.written[3] = color;
		return false;
	});
	bool discovering = g_interactScanPulseAt
		&& (LONG)(now - (g_interactScanPulseAt + holdMs)) < 0
		&& !(g_interactScanCovering && g_interactScanCoverLeft <= 0);
	if (discovering && HandleLookupUsable()) {
		InteractScanBindClasses();
		float eye[3]{};
		const bool haveEye = (g_campaignOriginOffset >= 0
			&& EntReadBlock(local, g_campaignOriginOffset, eye, sizeof(eye)))
			|| LocalEyePos(eye);
		if (haveEye && g_interactScanCcN > 0) {
			const int highest = EntHighestIndex();
			const int hi = highest < 2047 ? highest : 2047;
			if (!g_interactScanCovering) {
				g_interactScanCovering = true;
				g_interactScanCoverLeft = hi >= 33 ? hi - 32 : 0;
			}
			for (int n = 0; n < 160 && hi >= 33 && g_interactScanCoverLeft > 0; ++n) {
				if (g_interactScanCursor > hi) g_interactScanCursor = 33;
				const int index = g_interactScanCursor++;
				--g_interactScanCoverLeft;
				ClientClass* cc = EntClientClass(index);
				if (!InteractScanIsClass(cc)) continue;
				void* entity = EntGet(index);
				if (!entity) continue;
				float origin[3]{};
				if (g_campaignOriginOffset < 0
					|| !EntReadBlock(entity, g_campaignOriginOffset, origin, sizeof(origin)))
					continue;
				float dist2 = 0.f;
				for (int a = 0; a < 3; ++a) { float d = origin[a] - eye[a]; dist2 += d * d; }
				if (dist2 > radius2) continue;
				const int handle = CampaignOutlineHandle(entity);
				if (!handle) continue;
				g_interactScanSlots.Add(handle, [&](InteractScanSlot& slot) {
					slot.offAt = g_interactScanPulseAt + holdMs;
					return CampaignOutlineAcquire(slot.glow, entity, handle, kInteractScanKind, color, radius);
				});
			}
		}
	}
	if (g_interactScanPulseAt && !discovering && !g_interactScanSlots.Size()) {
		constexpr DWORD kInteractScanFxLife = 1400 + 420 + 420;
		if ((LONG)(now - g_interactScanPulseAt) >= (LONG)kInteractScanFxLife)
			g_interactScanPulseAt = 0;
	}
}

void CampaignOutlinePump() {
	// Driver-only, Paint thread: off path is O(1). At 5 Hz: <=32 roster slots
	// when Tank props or Tank bodies are enabled, current owners only, and
	// 128 discovery indices; no worker/hook/new entity. Laser sights share this pump.
	if (!g_optCampaignTankPropOutline && !g_optCampaignWitchOutline && !g_optCampaignTankBodyOutline
		&& !g_optLaserSightOutline && !g_campaignOwnedCount) {
		return;
	}
	const unsigned epoch = g_campaignMapEpoch.load(std::memory_order_relaxed);
	if (g_campaignSeenEpoch != epoch) {
		CampaignOutlineClear(false); // Old map: never restore into a new map, even if handles repeat.
		g_campaignSeenEpoch = epoch; g_campaignDiscoverCursor = 33; g_campaignNextAt = 0;
		g_campaignLaserModelKey = -1; // Precache string index is per map.
	}
	if (!g_engine || !EngInGame()) { if (g_campaignOwnedCount) CampaignOutlineClear(false); return; }
	const DWORD now = GetTickCount();
	if (g_campaignNextAt && (LONG)(now - g_campaignNextAt) < 0) return;
	g_campaignNextAt = now + 200;
	if (!HandleLookupUsable()) return; // No index-only fallback for ownership/restoration.
	if (g_campaignRoundReset.exchange(false, std::memory_order_acq_rel)) {
		CampaignOutlineClear(true);
		g_campaignDiscoverCursor = 33; g_campaignNextAt = 0;
	}
	const char* mode = ReadMpGamemode();
	void* local = EntGet(EngLocal()); int team = 0; uint8_t life = 1;
	const bool loading = EngDrawingLoading();
	const bool playing = SkeetoFeaturesOn() && !loading && !g_hudPostMissionQuiet
		&& !g_optPauseSampling
		&& EntRead(local, g_offTeam, &team) && team == 2 && EntRead(local, g_offLifeState, &life) && life == 0;
	// Hide-all world HUD releases campaign outlines only. Supply/interact scans keep their slots.
	const bool survivor = playing && !g_optHideAllWorldHud;
	if (!playing) {
		// Loading/teardown: drop ownership without SetGlowType writes. Restoring into
		// entities the client is destroying races the glow manager (client.dll+0x109541).
		if (g_campaignOwnedCount) CampaignOutlineClear(!loading);
		return;
	}
	if (!survivor) { CampaignOutlineClearGroups(true); return; }
	const bool campaign = mode && (!_stricmp(mode, "coop") || !_stricmp(mode, "realism"));
	if (!CampaignOutlineResolve()) return;
	if (g_optLaserSightOutline && g_campaignLaserModelKey <= 0)
		g_campaignLaserModelKey = LaserRoundModelKey(); // Paint, at most once per 200 ms until precache answers.
	float localOrigin[3]{};
	if (!EntReadBlock(local, g_campaignOriginOffset, localOrigin, sizeof(localOrigin))) return;
	auto within = [&](void* entity, int range) {
		float origin[3]{};
		if (!EntReadBlock(entity, g_campaignOriginOffset, origin, sizeof(origin))) return false;
		float d = 0.f; for (int i = 0; i < 3; ++i) { float v = origin[i] - localOrigin[i]; d += v * v; }
		return d <= (float)range * (float)range;
	};
	auto acquire = [&](auto& slots, void* entity, int handle, int kind, int color, int range) {
		slots.Add(handle, [&](CampaignOutlineSlot& slot) {
			return CampaignOutlineAcquire(slot, entity, handle, kind, color, range);
		});
	};
	uint32_t tankSlots = 0;
	bool tankPresent = false;
	const int tankBodyColor = (int)AcidOutlineColorRgb(g_campaignTankBodyColor);
	if (campaign && (g_optCampaignTankPropOutline || g_optCampaignTankBodyOutline)) for (int i = 1; i <= 32; ++i) {
		void* entity = EntGet(i); int zombie = 0, hp = 0, teamNum = 0; uint8_t alive = 1, ghost = 1, incap = 1;
		if (EntRead(entity, g_offZombieClass, &zombie) && zombie == 8
			&& EntRead(entity, g_offTeam, &teamNum) && teamNum == 3
			&& EntRead(entity, g_offHealth, &hp) && hp > 0
			&& EntRead(entity, g_offLifeState, &alive) && alive == 0
			&& EntRead(entity, g_offIsGhost, &ghost) && !ghost
			&& EntRead(entity, g_offIsIncapacitated, &incap) && !incap) {
			tankPresent = true;
			tankSlots |= uint32_t(1) << (i - 1);
			if (g_optCampaignTankBodyOutline) {
				const int handle = CampaignOutlineHandle(entity);
				if (handle) acquire(g_campaignTanks, entity, handle, 3, tankBodyColor, kCampaignBossOutlineRange);
			}
		}
	}
	auto refresh = [&](auto& slots, bool wanted, int color) {
		slots.RemoveIf([&](CampaignOutlineSlot& slot) {
			void* entity = EntFromHandleStrict(slot.handle);
			if (!entity) { CampaignOutlineForgetSlot(slot); return true; }
			const int slotRange = (slot.kind == 2 || slot.kind == 3 || slot.kind == 4) ? kCampaignBossOutlineRange
				: g_campaignOutlineRange;
			int current[4]{};
			const bool inRange = (slot.kind == 2 || slot.kind == 3 || slot.kind == 4) || within(entity, slotRange);
			if (!wanted || !inRange || !EntReadBlock(entity, g_campaignGlowTypeOffset, current, sizeof(current))
				|| memcmp(current, slot.written, sizeof(current)) != 0
				|| current[1] != slotRange || current[3] != color
				|| (slot.kind == 1 && !CampaignOutlineTankProp(entity))
				|| (slot.kind == 2 && !CampaignOutlineWitchAlive(entity))
				|| (slot.kind == 4 && !CampaignOutlineLaserSight(entity))
				|| (slot.kind == 3 && !(tankSlots & (uint32_t(1) << ((slot.handle & 0xFFF) - 1))))) {
				CampaignOutlineRestore(slot);
				return true;
			}
			return false;
		});
	};
	const int propColor = (int)AcidOutlineColorRgb(g_campaignTankPropColor);
	const int witchColor = (int)AcidOutlineColorRgb(g_campaignWitchColor);
	const int laserColor = (int)AcidOutlineColorRgb(5);
	const bool wantProps = campaign && g_optCampaignTankPropOutline && tankPresent;
	const bool wantWitch = campaign && g_optCampaignWitchOutline;
	refresh(g_campaignCars, wantProps, propColor);
	refresh(g_campaignWitches, wantWitch, witchColor);
	refresh(g_campaignTanks, campaign && g_optCampaignTankBodyOutline, tankBodyColor);
	refresh(g_campaignLasers, g_optLaserSightOutline, laserColor);
	if (!wantProps && !wantWitch && !g_optLaserSightOutline) return;
	const int highest = EntHighestIndex();
	const int hi = highest < 2047 ? highest : 2047;
	// A small entity list can wrap before the 128-slot budget is spent.
	// Rechecking the same index in this Paint cannot discover another entity.
	const int count = hi < 33 ? 0 : hi - 33 + 1;
	const int budget = count < 128 ? count : 128;
	for (int n = 0; n < budget; ++n) {
		if (g_campaignDiscoverCursor > hi) g_campaignDiscoverCursor = 33;
		const int index = g_campaignDiscoverCursor++;
		ClientClass* cc = EntClientClass(index);
		const bool witch = wantWitch && cc == g_campaignWitchClass;
		const bool prop = wantProps && cc == g_campaignCarClass;
		const bool laser = g_optLaserSightOutline && g_campaignLaserModelKey > 0 && LaserRoundIsUpgradeClass(cc);
		if (!witch && !prop && !laser) continue;
		void* entity = EntGet(index); if (!entity) continue;
		const int handle = CampaignOutlineHandle(entity); if (!handle) continue;
		if (laser) {
			if (!CampaignOutlineLaserSight(entity)) continue;
			if (g_campaignLasers.Size() < kCampaignLaserCap)
				acquire(g_campaignLasers, entity, handle, 4, laserColor, kCampaignBossOutlineRange);
		} else if (witch) {
			if (!CampaignOutlineWitchAlive(entity)) continue;
			acquire(g_campaignWitches, entity, handle, 2, witchColor, kCampaignBossOutlineRange);
		} else {
			if (!within(entity, g_campaignOutlineRange) || !CampaignOutlineTankProp(entity)) continue;
			acquire(g_campaignCars, entity, handle, 1, propColor, g_campaignOutlineRange);
		}
	}
}

static int SupplyScanKindByClass(const char* name) {
	if (!name) return -1;
	if (!strcmp(name, "CWeaponSpawn")) return 255;
	for (int i = 0; i < kSupplyScanKindCount; ++i) {
		if (kSupplyScanKinds[i].cls && !strcmp(name, kSupplyScanKinds[i].cls)) return i;
		if (kSupplyScanKinds[i].cls2 && !strcmp(name, kSupplyScanKinds[i].cls2)) return i;
	}
	return -1;
}

static int SupplyScanKindByWeaponId(int id) {
	if (id == 54) id = 22;
	for (int i = 0; i < kSupplyScanKindCount; ++i)
		if (kSupplyScanKinds[i].weaponId && kSupplyScanKinds[i].weaponId == id) return i;
	return -1;
}

static bool SupplyScanHasToken(const char* base, const char* stem) {
	const size_t n = strlen(stem);
	for (const char* p = base; *p; ++p)
		if (_strnicmp(p, stem, n) == 0) return true;
	return false;
}

static bool SupplyScanStemIn(const char* base, const char* stem) {
	if (!base || !stem || !stem[0]) return false;
	if (SupplyScanHasToken(base, stem)) return true;
	if (!_stricmp(stem, "golfclub")) return SupplyScanHasToken(base, "golf_club");
	if (!_stricmp(stem, "riotshield")) return SupplyScanHasToken(base, "riot_shield");
	if (!_stricmp(stem, "baseball_bat")) return SupplyScanHasToken(base, "w_bat");
	return false;
}

static int SupplyScanMeleeKind(void* ent) {
	if (!ent || g_offModelIndex < 0 || g_offModelIndex > 0x4000) return -1;
	int modelIndex = 0;
	if (!EntRead(ent, g_offModelIndex, &modelIndex) || modelIndex <= 0) return -1;
	const char* path = TeamHudModelNameInner(modelIndex, true);
	if (!path || !path[0]) return -1;
	int best = -1;
	size_t bestLen = 0;
	for (int i = 0; i < kSupplyScanKindCount; ++i) {
		const char* stem = kSupplyScanKinds[i].stem;
		if (!stem || !SupplyScanStemIn(path, stem)) continue;
		const size_t n = strlen(stem);
		if (n > bestLen) { best = i; bestLen = n; }
	}
	return best;
}

static bool SupplyScanKindEnabled(int kind) {
	if ((unsigned)kind >= (unsigned)kSupplyScanKindCount) return false;
	const unsigned cat = kSupplyScanKinds[kind].cat;
	if (cat > 4 || (g_supplyScanCatGate & (1u << cat)) == 0) return false;
	return (g_supplyScanFilter & (1ull << kind)) != 0;
}

static void SupplyScanBindClasses() {
	const unsigned epoch = g_campaignMapEpoch.load(std::memory_order_relaxed);
	if (g_supplyScanClassEpoch == epoch) return;
	g_supplyScanClassEpoch = epoch;
	g_supplyScanCcN = 0;
	g_supplyScanSpawnWeaponOff = -1;
	void* client = GetIface("client.dll", "VClient016");
	if (!client) return;
	using GetClasses = ClientClass*(__thiscall*)(void*);
	auto fn = (GetClasses)VGet(client, 7);
	if (!fn || !IsExec((void*)fn)) return;
	for (auto* cc = fn(client); cc && g_supplyScanCcN < (int)_countof(g_supplyScanCc); cc = cc->next) {
		const int kind = SupplyScanKindByClass(cc->name);
		if (kind < 0) continue;
		g_supplyScanCc[g_supplyScanCcN] = cc;
		g_supplyScanCcGroup[g_supplyScanCcN] = (uint8_t)kind;
		g_supplyScanCcWeaponOwnerOff[g_supplyScanCcN] =
			(cc->table) ? FindOffset(cc->table, "m_hOwner") : -1;
		++g_supplyScanCcN;
		if (kind == 255 && cc->table)
			g_supplyScanSpawnWeaponOff = FindOffset(cc->table, "m_weaponID");
		if (g_offModelIndex < 0 && cc->table)
			g_offModelIndex = FindOffset(cc->table, "m_nModelIndex");
	}
}

static int SupplyScanGroupOf(ClientClass* cc) {
	for (int i = 0; i < g_supplyScanCcN; ++i)
		if (g_supplyScanCc[i] == cc) return g_supplyScanCcGroup[i];
	return -1;
}

static int SupplyScanWeaponOwnerOff(ClientClass* cc) {
	for (int i = 0; i < g_supplyScanCcN; ++i)
		if (g_supplyScanCc[i] == cc) return g_supplyScanCcWeaponOwnerOff[i];
	return -1;
}

bool EntNetDormant(int index) {
	// IClientNetworkable::IsDormant is slot 7 on the supported L4D2 client ABI.
	void* net = EntNetworkable(index);
	if (!net) return true;
	using Fn = bool(__thiscall*)(void*);
	auto fn = (Fn)VGet(net, 7);
	if (!fn || !IsExec((void*)fn)) return false;
	__try {
		return fn(net);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return true;
	}
}

static bool SupplyScanWorldItem(void* entity, int index, int weaponOwnerOff) {
	// Match navigation item availability: no owner, no NODRAW, real model.
	// Depleted CWeaponSpawn often keeps its origin with model 0; outlining that
	// is the "air glow where the pickup used to be" bug after a later scan.
	int effects = 0;
	unsigned owner = 0;
	short model = 0;
	if (!entity || g_offEffects < 0 || g_offOwnerEntity < 0 || g_offModelIndex < 0)
		return false;
	if (index > 0 && EntNetDormant(index)) return false;
	if (!EntRead(entity, g_offEffects, &effects)
		|| !EntRead(entity, g_offOwnerEntity, &owner)
		|| !EntRead(entity, g_offModelIndex, &model))
		return false;
	if ((effects & kEfNoDraw) || (owner != 0 && owner != ~0u)) return false;
	if (model == 0 || model == -1) return false;
	if (weaponOwnerOff >= 0) {
		unsigned weaponOwner = 0;
		if (!EntRead(entity, weaponOwnerOff, &weaponOwner)) return false;
		if (weaponOwner != 0 && weaponOwner != ~0u) return false;
	}
	return true;
}

static bool SupplyScanProject(const float* world, float* outSx, float* outSy, int sw, int sh);

static void SupplyScanDrawRing(const float* center, float radius, int segs, int sw, int sh) {
	if (radius < 12.f) return;
	const int n = segs < 48 ? segs : 48;
	float sx[49], sy[49];
	bool ok[49];
	const float step = 6.2831853f / (float)n;
	for (int i = 0; i <= n; ++i) {
		const float t = (float)(i % n) * step;
		float p[3] = { center[0] + cosf(t) * radius, center[1] + sinf(t) * radius, center[2] };
		ok[i] = SupplyScanProject(p, &sx[i], &sy[i], sw, sh);
	}
	for (int i = 0; i < n; ++i) {
		if (!ok[i] || !ok[i + 1]) continue;
		SurfLine((int)sx[i], (int)sy[i], (int)sx[i + 1], (int)sy[i + 1]);
	}
}

static bool SupplyScanProject(const float* world, float* outSx, float* outSy, int sw, int sh) {
	using MatFn = const float*(__thiscall*)(void*);
	static MatFn s_getM = nullptr;
	if (!g_engine || !world || !outSx || !outSy) return false;
	if (!s_getM) {
		s_getM = (MatFn)VGet(g_engine, kEngWorldToScreenMatrix);
		if (!s_getM || !IsExec((void*)s_getM)) { s_getM = nullptr; return false; }
	}
	const float* m = s_getM(g_engine);
	if (!m) return false;
	const float x = world[0], y = world[1], z = world[2];
	const float w = m[12] * x + m[13] * y + m[14] * z + m[15];
	if (w < 0.001f) return false;
	const float inv = 1.f / w;
	const float nx = (m[0] * x + m[1] * y + m[2] * z + m[3]) * inv;
	const float ny = (m[4] * x + m[5] * y + m[6] * z + m[7]) * inv;
	*outSx = (sw * 0.5f) + (0.5f * nx * sw);
	*outSy = (sh * 0.5f) - (0.5f * ny * sh);
	return *outSx > -2000.f && *outSx < sw + 2000.f && *outSy > -2000.f && *outSy < sh + 2000.f;
}

static void SupplyScanDrawTicks(const float* center, float radius, int sw, int sh) {
	constexpr int kTicks = 8;
	const float step = 6.2831853f / (float)kTicks;
	for (int i = 0; i < kTicks; ++i) {
		const float t = (float)i * step;
		const float c = cosf(t), s = sinf(t);
		float bottom[3] = { center[0] + c * radius, center[1] + s * radius, center[2] };
		float top[3] = { bottom[0], bottom[1], bottom[2] + 48.f };
		float bx, by, tx, ty;
		if (!SupplyScanProject(bottom, &bx, &by, sw, sh) || !SupplyScanProject(top, &tx, &ty, sw, sh))
			continue;
		SurfLine((int)bx, (int)by, (int)tx, (int)ty);
	}
}

static bool SupplyScanSpokeTip(const float* center, float angle, float radius, int sw, int sh,
	float* x1, float* y1) {
	const float c = cosf(angle), s = sinf(angle);
	float tip[3] = { center[0] + c * radius, center[1] + s * radius, center[2] };
	return SupplyScanProject(tip, x1, y1, sw, sh);
}

static bool SupplyScanFootHub(const float* feet, float* sx, float* sy, int sw, int sh) {
	if (SupplyScanProject(feet, sx, sy, sw, sh)) return true;
	float ang[3]{};
	EngGetViewAngles(ang);
	const float yaw = ang[1] * 0.0174532925f;
	const float fx = cosf(yaw), fy = sinf(yaw);
	for (int step = 1; step <= 16; ++step) {
		const float d = (float)step * 8.f;
		float p[3] = { feet[0] + fx * d, feet[1] + fy * d, feet[2] };
		if (SupplyScanProject(p, sx, sy, sw, sh)) return true;
	}
	return false;
}

static void SupplyScanDrawGrid(void* local, DWORD now, DWORD pulseAt, int radius) {
	// Visual only. Spokes leave the center; rings stay after the front passes.
	// Shared by Supply Scan and Interactable Item Scan; pulseAt/radius are per caller.
	if (!pulseAt || radius < 12) return;
	const DWORD travel = 1400, hold = 420, fade = 420;
	const DWORD life = travel + hold + fade;
	const DWORD elapsed = now - pulseAt;
	if (elapsed > life) return;
	float reveal = 1.f;
	int alpha = 200;
	if (elapsed < travel)
		reveal = (float)elapsed / (float)travel;
	else if (elapsed > travel + hold)
		alpha = (int)(200 * (fade - (elapsed - travel - hold)) / fade);
	if (alpha < 8) return;
	float origin[3]{};
	if (g_offOrigin < 0 || !EntReadBlock(local, g_offOrigin, origin, sizeof(origin))) {
		if (!LocalEyePos(origin)) return;
		float view[3]{ 0.f, 0.f, 62.f };
		if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000)
			EntReadBlock(local, g_offViewOffset, view, sizeof(view));
		origin[2] -= view[2];
	}
	float center[3] = { origin[0], origin[1], origin[2] };
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 80 || sh < 80) return;
	const float full = (float)radius;
	const float front = full * reveal;
	float hubX = 0.f, hubY = 0.f;
	const bool hub = SupplyScanFootHub(center, &hubX, &hubY, sw, sh);
	// Bound DrawLine traffic: each SurfLine is an immediate surface call. Dense
	// rings plus a second arm while outlines are still live is what frozen the game.
	if (front >= 16.f && hub) {
		constexpr int kSpokes = 16;
		const float step = 6.2831853f / (float)kSpokes;
		for (int i = 0; i < kSpokes; ++i) {
			const bool major = (i % 4) == 0;
			const int spokeA = major ? (alpha * 4) / 5 : alpha / 3;
			if (spokeA < 8) continue;
			float x1 = 0.f, y1 = 0.f;
			if (!SupplyScanSpokeTip(center, (float)i * step, front, sw, sh, &x1, &y1)) continue;
			SurfColor(major ? 168 : 72, major ? 236 : 178, major ? 246 : 208, spokeA);
			SurfLine((int)hubX, (int)hubY, (int)x1, (int)y1);
		}
	}
	float rings[8]{};
	int ringN = 0;
	static const float kNear[] = { 80.f, 190.f, 380.f, 700.f };
	for (float radius : kNear) {
		if (radius >= full - 32.f) break;
		rings[ringN++] = radius;
	}
	const float outer[] = { full * 0.65f, full };
	for (float radius : outer) {
		if (ringN && radius < rings[ringN - 1] + 48.f) continue;
		if (ringN < 8) rings[ringN++] = radius;
	}
	bool frontDrawn = false;
	for (int i = 0; i < ringN; ++i) {
		const float ringR = rings[i];
		if (ringR > front + 12.f) break;
		if (fabsf(ringR - front) <= 24.f) {
			SurfColor(226, 255, 255, alpha);
			SupplyScanDrawRing(center, ringR, 24, sw, sh);
			SupplyScanDrawTicks(center, ringR, sw, sh);
			frontDrawn = true;
		} else {
			const bool major = (i % 2) == 1;
			const int ringA = major ? alpha / 2 : alpha / 3;
			if (ringA < 8) continue;
			SurfColor(major ? 110 : 64, major ? 210 : 168, major ? 230 : 198, ringA);
			SupplyScanDrawRing(center, ringR, major ? 24 : 20, sw, sh);
		}
	}
	if (!frontDrawn && front >= 12.f) {
		SurfColor(226, 255, 255, alpha);
		SupplyScanDrawRing(center, front, 24, sw, sh);
		SupplyScanDrawTicks(center, front, sw, sh);
	}
}

static void SupplyScanHudPublish() {
	g_supplyScanHudLive = g_optSupplyScanHud && g_supplyScanPulseAt != 0 && g_supplyScanHudKinds > 0;
}

void SupplyScanPump() {
	// Paint thread only. Closed and idle (option on, no pulse) return before any entity work.
	if (!g_optSupplyScan) {
		g_supplyScanHudKinds = 0;
		if (g_supplyScanOwned) SupplyScanClear(true);
		else { g_supplyScanPulseAt = 0; g_supplyScanArm = false; g_supplyScanRelease = false; }
		SupplyScanHudPublish();
		return;
	}
	// Idle: no key, no sweep, no outlines. Do not read the pawn or walk entities.
	if (!g_supplyScanRelease && !g_supplyScanArm && !g_supplyScanPulseAt && !g_supplyScanOwned) {
		SupplyScanHudPublish();
		return;
	}
	if (g_supplyScanRelease) { SupplyScanClear(true); g_supplyScanHudKinds = 0; SupplyScanHudPublish(); return; }
	if (!g_engine || !EngInGame() || EngDrawingLoading() || !SkeetoFeaturesOn()) {
		if (g_supplyScanOwned) SupplyScanClear(false);
		else g_supplyScanPulseAt = 0;
		g_supplyScanHudKinds = 0;
		SupplyScanHudPublish();
		return;
	}
	void* local = EntGet(EngLocal());
	int team = 0; uint8_t life = 1;
	if (!EntRead(local, g_offTeam, &team) || team != 2
		|| !EntRead(local, g_offLifeState, &life) || life != 0) {
		if (g_supplyScanOwned) SupplyScanClear(true);
		else { g_supplyScanPulseAt = 0; g_supplyScanArm = false; }
		g_supplyScanHudKinds = 0;
		SupplyScanHudPublish();
		return;
	}
	const DWORD now = GetTickCount();
	if (g_supplyScanArm) {
		g_supplyScanArm = false;
		// Cooldown only. A live pulse is cleared and restored first so mash starts
		// one clean scan instead of stacking outline work or being ignored.
		if (!g_supplyScanReadyAt || (LONG)(now - g_supplyScanReadyAt) >= 0) {
			if (g_supplyScanOwned || g_supplyScanPulseAt)
				SupplyScanClear(true);
			g_supplyScanPulseAt = now;
			g_supplyScanGridStart = SkeetoAnimationMs();
			g_supplyScanReadyAt = now + 750;
			g_supplyScanCursor = 33;
			g_supplyScanCovering = false;
			g_supplyScanCoverLeft = 0;
			memset(g_supplyScanHudSeen, 0, sizeof g_supplyScanHudSeen);
			memset(g_supplyScanHudCount, 0, sizeof g_supplyScanHudCount);
			g_supplyScanHudKinds = 0;
			if (g_optSupplyScanSound)
				EngEmitLocalSfxBus("skeeto/scan/scan.wav", 1.f, SfxEmitBus::ClientUx);
		}
	}
	if (g_optSupplyScanFx && g_supplyScanPulseAt)
		SupplyScanDrawGrid(local, SkeetoAnimationMs(), g_supplyScanGridStart, g_supplyScanRadius);
	if (!g_supplyScanPulseAt && !g_supplyScanOwned) { SupplyScanHudPublish(); return; }
	if (g_supplyScanNextAt && (LONG)(now - g_supplyScanNextAt) < 0) { SupplyScanHudPublish(); return; }
	g_supplyScanNextAt = now + 50;
	const int slotLimit = g_supplyScanSlotLimit < kSupplyScanSlotMin ? kSupplyScanSlotMin
		: g_supplyScanSlotLimit > kSupplyScanSlotMax ? kSupplyScanSlotMax : g_supplyScanSlotLimit;
	while (g_supplyScanOwned > slotLimit) {
		SupplyScanSlot* farthest = nullptr;
		for (auto& slot : g_supplyScanSlots) {
			if (!slot.glow.handle) continue;
			if (!farthest || slot.dist2 > farthest->dist2) farthest = &slot;
		}
		if (!farthest) break;
		SupplyScanDropSlot(*farthest, true);
	}

	for (auto& slot : g_supplyScanSlots) {
		if (!slot.glow.handle) continue;
		void* entity = EntFromHandleStrict(slot.glow.handle);
		const int index = slot.glow.handle & 0xFFF;
		const int group = slot.group < 4 ? slot.group : 0;
		const int color = (int)AcidOutlineColorRgb(g_supplyScanColor[group]);
		int current[4]{};
		if (!entity || (LONG)(now - slot.offAt) >= 0
			|| !SupplyScanWorldItem(entity, index, SupplyScanWeaponOwnerOff(EntClientClass(index)))
			|| !EntReadBlock(entity, g_campaignGlowTypeOffset, current, sizeof(current))) {
			SupplyScanDropSlot(slot, true);
			continue;
		}
		// Type 3 is the same through-wall glow as laser sights. A networked update
		// can clear type and color together; that slot is still ours until offAt.
		const bool stillOurs = current[3] == slot.glow.written[3] || current[0] == slot.glow.written[0];
		const bool released = current[0] == slot.glow.before[0] && current[3] == slot.glow.before[3];
		if (!stillOurs && !released) { SupplyScanDropSlot(slot, true); continue; }
		if (current[1] != kSupplyScanGlowRange)
			EntWrite(entity, g_campaignGlowTypeOffset + 4, kSupplyScanGlowRange);
		if (current[2] != 0)
			EntWrite(entity, g_campaignGlowTypeOffset + 8, 0);
		if (current[3] != color)
			CampaignOutlineWriteColor(entity, color);
		if (current[0] != 3 && g_campaignSetGlowType)
			g_campaignSetGlowType((uint8_t*)entity + g_campaignGlowOffset, 3);
		slot.glow.written[0] = 3;
		slot.glow.written[1] = kSupplyScanGlowRange;
		slot.glow.written[2] = 0;
		slot.glow.written[3] = color;
	}
	const int radius = g_supplyScanRadius;
	const float radius2 = (float)radius * (float)radius;
	const DWORD holdMs = (DWORD)g_supplyScanHoldSec * 1000u;
	bool discovering = g_supplyScanPulseAt
		&& (LONG)(now - (g_supplyScanPulseAt + holdMs)) < 0
		&& !(g_supplyScanCovering && g_supplyScanCoverLeft <= 0);
	if (discovering && HandleLookupUsable() && CampaignOutlineResolve()) {
		SupplyScanBindClasses();
		float eye[3]{};
		const bool haveEye = (g_campaignOriginOffset >= 0
			&& EntReadBlock(local, g_campaignOriginOffset, eye, sizeof(eye)))
			|| LocalEyePos(eye);
		if (haveEye) {
			const int highest = EntHighestIndex();
			const int hi = highest < 2047 ? highest : 2047;
			if (!g_supplyScanCovering) {
				g_supplyScanCovering = true;
				g_supplyScanCoverLeft = hi >= 33 ? hi - 32 : 0;
			}
			for (int n = 0; n < 160 && hi >= 33 && g_supplyScanCoverLeft > 0; ++n) {
				if (g_supplyScanCursor > hi) g_supplyScanCursor = 33;
				const int index = g_supplyScanCursor++;
				--g_supplyScanCoverLeft;
				ClientClass* cc = EntClientClass(index);
				int kind = SupplyScanGroupOf(cc);
				if (kind < 0) continue;
				void* entity = EntGet(index);
				if (!entity) continue;
				if (kind == 255) {
					int id = 0;
					if (g_supplyScanSpawnWeaponOff < 0 || !EntRead(entity, g_supplyScanSpawnWeaponOff, &id)) continue;
					kind = SupplyScanKindByWeaponId(id);
				}
				if (kind >= 0 && kSupplyScanKinds[kind].stem)
					kind = SupplyScanMeleeKind(entity);
				if (!SupplyScanKindEnabled(kind)) continue;
				const int group = kSupplyScanKinds[kind].group;
				if (!SupplyScanWorldItem(entity, index, SupplyScanWeaponOwnerOff(cc))) continue;
				float origin[3]{};
				if (g_campaignOriginOffset < 0 || !EntReadBlock(entity, g_campaignOriginOffset, origin, sizeof(origin)))
					continue;
				float dist2 = 0.f;
				for (int a = 0; a < 3; ++a) { float d = origin[a] - eye[a]; dist2 += d * d; }
				if (dist2 > radius2) continue;
				if (g_optSupplyScanHud && index >= 0 && index < 2048 && kind >= 0 && kind < kSupplyScanKindCount) {
					const unsigned byte = (unsigned)index >> 3;
					const unsigned bit = 1u << (index & 7);
					if (!(g_supplyScanHudSeen[byte] & bit)) {
						g_supplyScanHudSeen[byte] |= (uint8_t)bit;
						if (g_supplyScanHudCount[kind] < 999) {
							if (!g_supplyScanHudCount[kind]) ++g_supplyScanHudKinds;
							++g_supplyScanHudCount[kind];
						}
					}
				}
				const int handle = CampaignOutlineHandle(entity);
				if (!handle) continue;
				bool already = false;
				SupplyScanSlot* freeSlot = nullptr;
				SupplyScanSlot* farthest = nullptr;
				for (auto& slot : g_supplyScanSlots) {
					if (slot.glow.handle == handle) { already = true; break; }
					if (!slot.glow.handle) { if (!freeSlot) freeSlot = &slot; continue; }
					if (!farthest || slot.dist2 > farthest->dist2) farthest = &slot;
				}
				if (already) continue;
				if (g_supplyScanOwned >= slotLimit) {
					if (!(farthest && dist2 + 4096.f < farthest->dist2)) continue;
					SupplyScanDropSlot(*farthest, true);
					freeSlot = farthest;
				}
				if (!freeSlot) continue;
				const int color = (int)AcidOutlineColorRgb(g_supplyScanColor[group]);
				if (!CampaignOutlineAcquire(freeSlot->glow, entity, handle, 5, color, kSupplyScanGlowRange)) continue;
				freeSlot->offAt = now + holdMs;
				freeSlot->dist2 = dist2;
				freeSlot->group = (uint8_t)group;
				++g_supplyScanOwned;
			}
		}
	}
	if (g_supplyScanPulseAt && !discovering && !g_supplyScanOwned) {
		constexpr DWORD kSupplyScanFxLife = 1400 + 420 + 420;
		if ((LONG)(now - g_supplyScanPulseAt) >= (LONG)kSupplyScanFxLife)
			g_supplyScanPulseAt = 0;
	}
	SupplyScanHudPublish();
}



void CampaignOutlineInvokeSetGlowType(void* glowEntity, int type) {
	if (g_campaignSetGlowType)
		g_campaignSetGlowType(glowEntity, type);
}

int CampaignOutlineGlowOffset() { return g_campaignGlowOffset; }
int CampaignOutlineGlowTypeOffset() { return g_campaignGlowTypeOffset; }
ClientClass* CampaignOutlineCarClass() { return g_campaignCarClass; }

void CampaignOutlineForgetSlot(CampaignOutlineSlot& slot) {
	slot = {};
	if (g_campaignOwnedCount > 0)
		--g_campaignOwnedCount;
}

bool g_campaignOutlineRejected = false;
bool g_interactScanArm = false;
bool g_interactScanRelease = false;
bool g_supplyScanArm = false;
bool g_supplyScanRelease = false;
bool g_supplyScanHudLive = false;
int g_supplyScanHudKinds = 0;
uint16_t g_supplyScanHudCount[kSupplyScanKindCount]{};
uint8_t g_supplyScanHudSeen[256]{};
