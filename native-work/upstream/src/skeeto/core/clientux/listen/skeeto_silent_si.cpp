#include "hud/skeeto_infected_portrait.h"
#include "clientux/listen/skeeto_silent_si.h"
#include "clientux/listen/skeeto_silent_si_bus_externs.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include <cstdio>
#include <cstring>

static SurfOwnedHudFont hudLayoutFontSlot;
static SurfOwnedHudFont siWarnIconFontSlot;

static unsigned long g_siWarnIconFont = 0;

// Local-only fallback for the long-standing silent-SI edge case. Event callbacks
// only enqueue userids; this bounded player-slot sampler and engine sound call run
// on the established Paint/game thread.
static constexpr DWORD kSilentSiScanMs = 100u;
static constexpr DWORD kSilentSiCooldownMs = 4000u;
static constexpr DWORD kSilentSiPendingMs = 1500u;
static constexpr float kSilentSiTriggerDistSq = 300.f * 300.f;
static constexpr float kSilentSiRearmDistSq = 400.f * 400.f;
static constexpr int kSilentSiPendingCap = 8;

struct SilentSiSlot {
	void* entity = nullptr; // identity tag only; never dereferenced after sampling
	int zombieClass = 0;
	bool wasEligible = false;
	bool spawnPending = false;
	bool spawnDone = false;
	bool proximityArmed = true;
	DWORD lastEmitAt = 0;
	DWORD hudUntil = 0;
	bool hudProximity = false;
};

struct SilentSiPendingSpawn {
	int userId = 0;
	DWORD queuedAt = 0;
};

static SilentSiSlot g_silentSiSlots[33]{};
static SilentSiPendingSpawn g_silentSiPending[kSilentSiPendingCap]{};
static int g_silentSiPendingCount = 0;
static DWORD g_silentSiScanAt = 0;
static DWORD g_silentSiPrepareRetryAt = 0;
static DWORD g_silentSiTestAt = 0;
static bool g_silentSiSuppressExistingOnce = false;
bool g_silentSiSoundsPrepared = false;
static int g_silentSiSoundsPreparedMode = -1; // which source the precache above belongs to

static const char* const kSilentSiClassSound[7] = {
	nullptr,
	"player/smoker/voice/alert/smoker_alert_01.wav",
	"player/boomer/voice/alert/male_boomer_alert_04.wav",
	"player/hunter/voice/alert/hunter_alert_01.wav",
	"player/spitter/voice/alert/spitter_alert_01.wav",
	"player/jockey/voice/alert/jockey_02.wav",
	"player/charger/voice/alert/charger_alert_01.wav",
};
static const char* const kSilentSiFemaleBoomerSound =
	"player/boomer/voice/alert/female_boomer_alert_04.wav";
// Source option 1: vanilla spawn music. The "s" variants are the alternate stingers; the
// first file of each pair is the one used here (mono 44.1 kHz, same format as the alerts).
static const char* const kSilentSiMusicSound[7] = {
	nullptr,
	"music/bacteria/smokerbacteria.wav",
	"music/bacteria/boomerbacteria.wav",
	"music/bacteria/hunterbacteria.wav",
	"music/bacteria/spitterbacteria.wav",
	"music/bacteria/jockeybacteria.wav",
	"music/bacteria/chargerbacteria.wav",
};

static const char* SilentSiClassName(int zombieClass) {
	switch (zombieClass) {
	case 1: return "smoker";
	case 2: return "boomer";
	case 3: return "hunter";
	case 4: return "spitter";
	case 5: return "jockey";
	case 6: return "charger";
	default: return "unknown";
	}
}

static const char* SilentSiPickSound(int zombieClass, void* entity) {
	if (zombieClass < 1 || zombieClass > 6) return nullptr;
	if (g_optClientSilentSiSource == 1)
		return kSilentSiMusicSound[zombieClass];
	if (zombieClass == 2 && entity && g_offModelIndex >= 0 && g_offModelIndex <= 0x4000) {
		const int modelIndex = *(const int*)((const uint8_t*)entity + g_offModelIndex);
		const char* model = TeamHudModelNameInner(modelIndex, true);
		if (model && (strstr(model, "boomette") || strstr(model, "female_boomer")))
			return kSilentSiFemaleBoomerSound;
	}
	return kSilentSiClassSound[zombieClass];
}

bool SilentSiPrepareSounds() {
	if (g_silentSiSoundsPrepared && g_silentSiSoundsPreparedMode == g_optClientSilentSiSource)
		return true;
	if (!g_engineSound || !IfaceAlive(g_engineSound)) return false;
	using IsPrecachedFn = bool(__thiscall*)(void*, const char*);
	using PrecacheFn = bool(__thiscall*)(void*, const char*, bool, bool);
	auto isPrecached = (IsPrecachedFn)VGet(g_engineSound, 1);
	auto precache = (PrecacheFn)VGet(g_engineSound, 0);
	if (!isPrecached || !precache || !IsExec((void*)isPrecached) || !IsExec((void*)precache)) return false;
	bool ok = true;
	auto want = [&](const char* sample) {
		if (!sample || !sample[0]) return false;
		if (isPrecached(g_engineSound, sample)) return true;
		if (precache(g_engineSound, sample, false, false)) return true;
		ok = false;
		return false;
	};
	if (g_optClientSilentSiSource == 1) {
		for (int i = 1; i <= 6; ++i) {
			if (!want(kSilentSiMusicSound[i])) want(kSilentSiClassSound[i]);
		}
	} else {
		for (int i = 1; i <= 6; ++i) want(kSilentSiClassSound[i]);
		want(kSilentSiFemaleBoomerSound);
	}
	if (!ok) return false;
	g_silentSiSoundsPreparedMode = g_optClientSilentSiSource;
	g_silentSiSoundsPrepared = true;
	return true;
}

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


void SilentSiClear(bool suppressExisting) {
	memset(g_silentSiSlots, 0, sizeof(g_silentSiSlots));
	memset(g_silentSiPending, 0, sizeof(g_silentSiPending));
	g_silentSiPendingCount = 0;
	g_silentSiScanAt = 0;
	g_silentSiTestAt = 0;
	g_silentSiSuppressExistingOnce = suppressExisting;
}

void SilentSiOnPlayerSpawn(void* ev) {
	if (!ev || !g_optClientSilentSi || !SkeetoFeaturesOn()) return;
	const int userId = EvInt(ev, "userid", 0);
	if (userId <= 0) return;
	const DWORD now = GetTickCount();
	for (int i = 0; i < g_silentSiPendingCount; ++i) {
		if (g_silentSiPending[i].userId == userId) {
			g_silentSiPending[i].queuedAt = now;
			return;
		}
	}
	if (g_silentSiPendingCount >= kSilentSiPendingCap) {
		memmove(&g_silentSiPending[0], &g_silentSiPending[1],
			sizeof(g_silentSiPending[0]) * (kSilentSiPendingCap - 1));
		g_silentSiPendingCount = kSilentSiPendingCap - 1;
	}
	g_silentSiPending[g_silentSiPendingCount++] = { userId, now };
}

static void SilentSiRemovePending(int index) {
	if (index < 0 || index >= g_silentSiPendingCount) return;
	if (index + 1 < g_silentSiPendingCount) {
		memmove(&g_silentSiPending[index], &g_silentSiPending[index + 1],
			sizeof(g_silentSiPending[0]) * (g_silentSiPendingCount - index - 1));
	}
	--g_silentSiPendingCount;
}

static void SilentSiResolvePending(DWORD now) {
	int attempts = 0;
	for (int i = 0; i < g_silentSiPendingCount && attempts < 2;) {
		++attempts;
		const int entIndex = EngPlayerForUserID(g_silentSiPending[i].userId);
		if (entIndex > 0 && entIndex <= 32) {
			g_silentSiSlots[entIndex] = {};
			g_silentSiSlots[entIndex].spawnPending = true;
			g_silentSiSlots[entIndex].proximityArmed = true;
			SilentSiRemovePending(i);
			continue;
		}
		if ((DWORD)(now - g_silentSiPending[i].queuedAt) >= kSilentSiPendingMs) {
			SilentSiRemovePending(i);
			continue;
		}
		++i;
	}
}

bool SilentSiPlayerSpanReadable(void* entity) {
	if (!entity) return false;
	size_t need = (size_t)g_offOrigin + sizeof(float) * 3;
	auto include = [&](int offset, size_t bytes) {
		if (offset < 0) return;
		const size_t end = (size_t)offset + bytes;
		if (end > need) need = end;
	};
	include(g_offTeam, sizeof(int));
	include(g_offLifeState, sizeof(uint8_t));
	include(g_offZombieClass, sizeof(int));
	include(g_offIsGhost, sizeof(uint8_t));
	if (g_offModelIndex >= 0 && g_offModelIndex <= 0x4000)
		include(g_offModelIndex, sizeof(int));
	if (g_offObserverMode >= 0 && g_offObserverMode <= 0x4000)
		include(g_offObserverMode, sizeof(int));
	return skmem::SpanProbeAt(entity, need, (uintptr_t)_ReturnAddress());
}

static bool SilentSiLocalOrigin(float out[3]) {
	if (!out || !g_engine || !g_entlist || !EngInGame()) return false;
	if (g_offTeam < 0 || g_offTeam > 0x4000
		|| g_offLifeState < 0 || g_offLifeState > 0x4000
		|| g_offOrigin < 0 || g_offOrigin > 0x4000) return false;
	const int local = EngLocal();
	if (local <= 0 || local > 32) return false;
	void* me = EntGet(local);
	if (!SilentSiPlayerSpanReadable(me)) return false;
	const int* team = (const int*)((const uint8_t*)me + g_offTeam);
	const uint8_t* life = (const uint8_t*)me + g_offLifeState;
	const float* origin = (const float*)((const uint8_t*)me + g_offOrigin);
	if (*team != 2 || *life != 0) return false;
	if (g_offObserverMode >= 0 && g_offObserverMode <= 0x4000) {
		const int* observer = (const int*)((const uint8_t*)me + g_offObserverMode);
		if (*observer != 0) return false;
	}
	out[0] = origin[0]; out[1] = origin[1]; out[2] = origin[2];
	return true;
}

void SilentSiTick() {
	if (!g_optClientSilentSi || !SkeetoFeaturesOn()) return;
	const DWORD now = GetTickCount();
	// LevelInit can run before IEngineSound is ready. Retry preparation from the
	// game-thread tick so an enabled source does not remain permanently
	// silent after that one early failure.
	if (!g_silentSiSoundsPrepared && (!g_silentSiPrepareRetryAt
		|| (LONG)(now - g_silentSiPrepareRetryAt) >= 0)) {
		g_silentSiPrepareRetryAt = now + 1000u;
		(void)SilentSiPrepareSounds();
	}
	if (g_silentSiScanAt && (DWORD)(now - g_silentSiScanAt) < kSilentSiScanMs) return;
	g_silentSiScanAt = now;
	if (!g_engineSound || !g_entlist || !g_engine) return;
	if (g_offTeam < 0 || g_offTeam > 0x4000
		|| g_offLifeState < 0 || g_offLifeState > 0x4000
		|| g_offZombieClass < 0 || g_offZombieClass > 0x4000
		|| g_offIsGhost < 0 || g_offIsGhost > 0x4000
		|| g_offOrigin < 0 || g_offOrigin > 0x4000) return;
	float localOrigin[3]{};
	if (!SilentSiLocalOrigin(localOrigin)) return;
	if (g_silentSiTestAt && (LONG)(now - g_silentSiTestAt) >= 0) {
		g_silentSiTestAt = 0;
		// Check tone for the smoker class, using whichever source is selected.
		const char* probe = SilentSiPickSound(1, nullptr);
		const int guid = EngEmitLocalSpatialVoice(EngLocal(), probe, localOrigin);
		Log("silent-si: toggle test smoker=%s guid=%d ok=%d",
			probe ? probe : "?", guid, guid >= 0 ? 1 : 0);
	}
	SilentSiResolvePending(now);

	const bool suppressExisting = g_silentSiSuppressExistingOnce;
	bool attemptedThisScan = false;
	for (int i = 1; i <= 32; ++i) {
		void* e = EntGet(i);
		if (!SilentSiPlayerSpanReadable(e)) {
			g_silentSiSlots[i] = {};
			continue;
		}
		const int* team = (const int*)((const uint8_t*)e + g_offTeam);
		const uint8_t* life = (const uint8_t*)e + g_offLifeState;
		const int* zombieClass = (const int*)((const uint8_t*)e + g_offZombieClass);
		const uint8_t* ghost = (const uint8_t*)e + g_offIsGhost;
		const float* origin = (const float*)((const uint8_t*)e + g_offOrigin);
		const int zc = *zombieClass;
		const bool eligible = *team == 3 && *life == 0 && *ghost == 0 && zc >= 1 && zc <= 6;
		SilentSiSlot& slot = g_silentSiSlots[i];
		if (slot.entity != e || slot.zombieClass != zc) {
			slot = {};
			slot.entity = e;
			slot.zombieClass = zc;
			slot.proximityArmed = true;
			if (eligible) slot.spawnPending = true;
		} else if (eligible && !slot.wasEligible) {
			slot.spawnPending = true;
			slot.spawnDone = false;
			slot.proximityArmed = true;
		}
		slot.wasEligible = eligible;
		if (!eligible) continue;

		float distSq = -1.f;
		if (g_optClientSilentSiProximity || g_optClientSiProximityHud) {
			const float dx = origin[0] - localOrigin[0];
			const float dy = origin[1] - localOrigin[1];
			const float dz = origin[2] - localOrigin[2];
			 distSq = dx * dx + dy * dy + dz * dz;
		}
		if (g_optClientSiProximityHud && distSq >= 0.f) {
			if (distSq <= kSilentSiTriggerDistSq) {
				slot.hudUntil = now + 220u;
				slot.hudProximity = true;
			} else if (slot.hudProximity && distSq >= kSilentSiRearmDistSq) {
				slot.hudUntil = 0;
				slot.hudProximity = false;
			}
		}
		if (suppressExisting) {
			slot.spawnPending = false;
			slot.spawnDone = true;
			slot.proximityArmed = !g_optClientSilentSiProximity
				|| distSq > kSilentSiTriggerDistSq;
			continue;
		}

		if (g_optClientSilentSiProximity && !slot.proximityArmed
			&& distSq >= kSilentSiRearmDistSq)
			slot.proximityArmed = true;
		if (attemptedThisScan) continue;

		bool shouldEmit = false;
		const char* reason = nullptr;
		if (slot.spawnPending && !slot.spawnDone) {
			shouldEmit = true;
			reason = "spawn";
			slot.spawnPending = false;
			slot.spawnDone = true;
		} else if (g_optClientSilentSiProximity && slot.proximityArmed
			&& distSq <= kSilentSiTriggerDistSq
			&& (!slot.lastEmitAt || (DWORD)(now - slot.lastEmitAt) >= kSilentSiCooldownMs)) {
			shouldEmit = true;
			reason = "proximity";
		}
		if (!shouldEmit) continue;

		attemptedThisScan = true;
		const char* sample = SilentSiPickSound(zc, e);
		const int guid = EngEmitLocalSpatialVoice(i, sample, origin);
		const bool emitted = guid >= 0;
		if ((strcmp(reason, "spawn") == 0 && g_optClientSiSpawnHud)
			|| (strcmp(reason, "proximity") == 0 && g_optClientSiProximityHud)) {
			slot.hudUntil = now + (strcmp(reason, "spawn") == 0 ? 2600u : 1800u);
			slot.hudProximity = strcmp(reason, "proximity") == 0;
		}
		if (!strcmp(reason, "proximity")
			|| (g_optClientSilentSiProximity && distSq <= kSilentSiTriggerDistSq))
			slot.lastEmitAt = now;
		if (g_optClientSilentSiProximity && distSq <= kSilentSiTriggerDistSq)
			slot.proximityArmed = false;
		Log("silent-si: %s %s ent=%d distance2=%.0f sample=%s guid=%d ok=%d",
			reason, SilentSiClassName(zc), i, distSq, sample ? sample : "-", guid, emitted ? 1 : 0);
	}
	g_silentSiSuppressExistingOnce = false;
}

void SilentSiDrawWarningIcon(int zc, bool /*proximity*/, int cx, int cy, int scale, int alpha,
	COLORREF colorOverride) {
	const int tex = HudBindInfectedPortrait(zc);
	if (tex < 0) return; // Both callers keep their text label.
	const int size = HudScalePx(44, scale);
	const int x = cx - size / 2, y = cy - size / 2;
	const COLORREF tint = colorOverride == CLR_INVALID ? RGB(255, 255, 255) : colorOverride;
	SurfColor(GetRValue(tint), GetGValue(tint), GetBValue(tint), alpha);
	SurfDrawTextured(x, y, x + size, y + size, tex);
}

static void SilentSiDrawWarningBadge(int zc, bool proximity, int x, int y, int scale, int /*alpha*/) {
	if (g_siWarnStyle) {
		static const wchar_t* kNames[7] = { L"", L"SMOKER", L"BOOMER", L"HUNTER", L"SPITTER", L"JOCKEY", L"CHARGER" };
		static const COLORREF kColors[7] = {
			0, RGB(188, 198, 112), RGB(255, 204, 48), RGB(66, 145, 215),
			RGB(132, 225, 34), RGB(224, 42, 145), RGB(242, 58, 42)
		};
		const int centerX = x + HudScalePx(42, scale);
		SilentSiDrawWarningIcon(zc, proximity, centerX, y + HudScalePx(22, scale), scale, 255);
		if (g_siWarnIconFont) {
			wchar_t name[32]{};
			swprintf_s(name, 32, proximity ? L">>>%s<<<" : L"%s", kNames[zc]);
			const int nameW = SurfTextWFont(g_siWarnIconFont, name);
			SurfTextAt(g_siWarnIconFont, centerX - nameW / 2, y + HudScalePx(47, scale), kColors[zc], name);
		}
		return;
	}
	if (zc < 1 || zc > 6 || !g_hudFont) return;
	static const wchar_t* kNames[7] = { L"", L"SMOKER", L"BOOMER", L"HUNTER", L"SPITTER", L"JOCKEY", L"CHARGER" };
	static const COLORREF kColors[7] = { 0, RGB(235, 76, 76), RGB(185, 210, 80), RGB(92, 151, 255), RGB(90, 230, 90), RGB(255, 157, 62), RGB(170, 145, 190) };
	wchar_t label[24]{};
	swprintf_s(label, 24, proximity ? L">>>%s<<<" : L"%s", kNames[zc]);
	unsigned long font = HudAcquireLayoutFont(HudScalePx(22, scale), hudLayoutFontSlot, 800);
	if (!font) font = g_hudFont;
	SurfTextAt(font, x, y, kColors[zc], label);
}
void ClampSiWarningHud() {
	if (g_siWarnStyle < 0) g_siWarnStyle = 0;
	if (g_siWarnStyle > 1) g_siWarnStyle = 1;
	if (g_siWarnAlign < 0) g_siWarnAlign = 0;
	if (g_siWarnAlign > 5) g_siWarnAlign = 5;
	ClampHudAbsCoord(g_siWarnAbs, &g_siWarnOffX, &g_siWarnOffY,
		(g_siWarnAlign == 4 || g_siWarnAlign == 5) ? -400 : 0,
		(g_siWarnAlign == 4 || g_siWarnAlign == 5) ? 400 : 600);
	g_siWarnScale = HudClampScale(g_siWarnScale);
}

void SilentSiWarningHudPaint() {
	const bool preview = HudMenuPage(kMenuPageSiWarningHud);
	if ((!g_optClientSilentSi && !preview) || (!g_optClientSiSpawnHud && !g_optClientSiProximityHud && !preview)) return;
	if (!MenuEnsureSurf()) return;
	SurfEnsureHudFont();
	const DWORD now = GetTickCount();
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int sc = HudClampScale(g_siWarnScale);
	unsigned long font = 0;
	if (!g_siWarnStyle) {
		if (!g_hudFont) return;
		font = HudAcquireLayoutFont(HudScalePx(22, sc), hudLayoutFontSlot, 800);
		if (!font) font = g_hudFont;
	} else {
		g_siWarnIconFont = HudAcquireLayoutFont(HudScalePx(14, sc), siWarnIconFontSlot, 800);
		if (!g_siWarnIconFont) return;
	}
	static const wchar_t* kNames[7] = { L"", L"SMOKER", L"BOOMER", L"HUNTER", L"SPITTER", L"JOCKEY", L"CHARGER" };
	int panelW = HudScalePx(84, sc);
	int panelH = HudScalePx(66, sc);
	if (!g_siWarnStyle) {
		panelW = 0;
		for (int zc = 1; zc <= 6; ++zc) {
			const int normalW = SurfTextWFont(font, kNames[zc]);
			wchar_t nearName[24]{};
			swprintf_s(nearName, 24, L">>>%s<<<", kNames[zc]);
			const int nearW = SurfTextWFont(font, nearName);
			if (normalW > panelW) panelW = normalW;
			if (nearW > panelW) panelW = nearW;
		}
		panelW += HudScalePx(8, sc);
		panelH = HudScalePx(30, sc);
	}
	int x = 0, y = 0;
	ClampSiWarningHud();
	HudFinalizePos(&g_siWarnAbs, &g_siWarnOffX, &g_siWarnOffY, g_siWarnAlign, sw, sh, panelW, panelH, &x, &y);
	int count = 0;
	for (int i = 1; i <= 32 && count < 6; ++i) {
		SilentSiSlot& slot = g_silentSiSlots[i];
		if (!slot.hudUntil || (LONG)(now - slot.hudUntil) >= 0) { slot.hudUntil = 0; continue; }
		if (slot.hudProximity ? !g_optClientSiProximityHud : !g_optClientSiSpawnHud) continue;
		if (slot.zombieClass < 1 || slot.zombieClass > 6) continue;
		SilentSiDrawWarningBadge(slot.zombieClass, slot.hudProximity, x, y, sc, 255);
		count = 1;
		break;
	}
	if (count > 0) return;
	if (!preview && !HudLayoutPeer(g_optClientSilentSi && (g_optClientSiSpawnHud || g_optClientSiProximityHud), kMenuPageSiWarningHud))
		return;
	const bool isNear = g_optClientSiProximityHud && !g_optClientSiSpawnHud;
	SilentSiDrawWarningBadge(1, isNear, x, y, sc, 190);
}

void SilentSiMenuInvalidatePrepared() { g_silentSiSoundsPreparedMode = -1; }
void SilentSiMenuArmProximitySlots() {
	for (int i = 1; i <= 32; ++i) {
		g_silentSiSlots[i].proximityArmed = true;
		g_silentSiSlots[i].lastEmitAt = 0;
	}
}
void SilentSiMenuScheduleTestIfInGame() {
	if (EngInGame()) g_silentSiTestAt = GetTickCount() + 450u;
}
