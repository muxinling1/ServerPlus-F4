#include "clientux/combat/skeeto_throw_notice.h"
#include "shared/skeeto_animation_clock.h"

#include "clientux/combat/skeeto_throw_notice_externs.h"
#include "clientux/combat/skeeto_throw_voice.h"
#include "clientux/combat/skeeto_si_health_bus_externs.h"
#include "clientux/combat/skeeto_hit_feedback_runtime_externs.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "shared/skeeto_recv_proxy.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "clientux/combat/skeeto_style.h"
#include "platform/skeeto_game_files.h"
#include "clientux/system/skeeto_catalog_precache.h"
#include "clientux/system/skeeto_catalog_precache_externs.h"
#include "clientux/system/skeeto_throw_land.h"
#include "clientux/system/skeeto_sound_volume_bus_externs.h"

#include <cstdio>
#include <cstring>
#include <intrin.h>

// =============================================================================
// Teammate throwable notice HUD — RecvProp queue + custom HUD paint.
// Settings/INI → notice_hud_settings; menu stays on the bus.
// =============================================================================

struct ThrowNoticeProp { uint8_t* prop = nullptr; RecvVarProxyFn original = nullptr; };
static ThrowNoticeProp g_throwNoticeProps[3]{};
static unsigned g_throwNoticePropCount = 0;
static void* g_throwNoticeClasses[3]{};

static int g_throwNoticeUserId = 0;
static int g_throwNoticeKind = 0;
static DWORD g_throwNoticeUntil = 0;
static wchar_t g_throwNoticeName[24]{};

struct ThrowNoticeJob { void* entity; int index, thrower; DWORD at; };
static ThrowNoticeJob g_throwNoticeQueue[32]{};
static unsigned g_throwNoticeQueued = 0;
static SRWLOCK g_throwNoticeLock = SRWLOCK_INIT;
static std::atomic<bool> g_throwNoticeWanted{false};
static std::atomic<bool> g_throwNoticeHooksOn{false};
static unsigned long g_throwNoticeSeen[2048]{};

// =============================================================================
// CF throw voice — replace the local player's own grenade/boomerjar callouts
// with the chosen kill-voice pack. Reuses the recv queue above; no new hook.
// =============================================================================
bool g_optCfThrowVoice = false;
std::atomic<bool> g_cfThrowVoiceReady{false};
static std::atomic<bool> g_cfThrowHookWanted{false};
static DlcFx g_cfThrowFx[3]{};

// Owned by the Paint/game thread, including the guarded EmitSound callback.
static skthrowvoice::Evidence g_cfThrowEvidence;
static unsigned g_cfThrowEpoch = ~0u;
static int g_cfThrowPredictedHandle = 0;
static int g_cfThrowLocal = 0;
static bool g_cfThrowAvailable[3]{};

static bool CfThrowAssetExists(const char* path) {
	if (!path || !path[0] || skthrowvoice::Classify(path) != skthrowvoice::Callout::None) return false;
	char resource[104]{};
	snprintf(resource, sizeof(resource), "sound/%s", path);
	return DlcGameFileExists(resource);
}

static bool CfThrowVoiceRefresh() {
	static unsigned generation = ~0u, epoch = ~0u;
	static char selected[48]{};
	static bool any = false;
	const bool wanted = g_optCfThrowVoice && g_optSound && g_optSfxVol > 0
		&& g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn() && !g_optPauseSampling
		&& g_paintInGame.load(std::memory_order_relaxed) && !g_paintLoading.load(std::memory_order_relaxed)
		&& !g_hudPostMissionQuiet && FeedbackLocalSurvivorActive();
	if (!wanted) return false;
	const char* id = DlcGetSoundSelected("ci");
	if (!_stricmp(id, "follow")) id = DlcGetSelected("ci");
	const unsigned world = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
	const unsigned catalog = DlcCatalogGeneration();
	if (generation == catalog && epoch == world && !_stricmp(selected, id)) return any;
	g_cfThrowEvidence = {};
	g_cfThrowVoiceReady.store(false, std::memory_order_release);
	if (!DlcEngineCatalogReady()) return false;
	generation = catalog; epoch = world;
	strncpy_s(selected, id, _TRUNCATE);
	any = false;
	static const char* keys[] = {"throw_molotov", "throw_pipe", "throw_vomitjar"};
	for (int i = 0; i < 3; ++i) {
		DlcFx& fx = g_cfThrowFx[i];
		g_cfThrowAvailable[i] = false;
		if (!DlcResolveKillVoiceNamed("ci", keys[i], &fx)) continue;
		if (!CfThrowAssetExists(fx.sound)) fx.sound[0] = 0;
		int kept = 0;
		for (int n = 0; n < fx.soundExtraCount; ++n) {
			if (!CfThrowAssetExists(fx.soundExtra[n])) continue;
			if (kept != n) memcpy(fx.soundExtra[kept], fx.soundExtra[n], sizeof(fx.soundExtra[n]));
			++kept;
		}
		fx.soundExtraCount = kept;
		g_cfThrowAvailable[i] = fx.sound[0] || kept;
		any = any || g_cfThrowAvailable[i];
	}
	return any;
}

bool CfThrowVoiceHooksWanted() {
	return g_cfThrowHookWanted.load(std::memory_order_acquire)
		&& g_run.load(std::memory_order_relaxed);
}

static bool CfThrowVoiceCanReplace() {
	if (!g_cfThrowVoiceReady.load(std::memory_order_acquire)
		|| !g_paintTid || GetCurrentThreadId() != g_paintTid) return false;
	if (!g_optCfThrowVoice || !g_optSound || g_optSfxVol <= 0
		|| g_optPauseSampling || g_hudPostMissionQuiet || !SkeetoFeaturesOn()
		|| !g_run.load(std::memory_order_relaxed)
		|| !g_paintInGame.load(std::memory_order_relaxed) || g_paintLoading.load(std::memory_order_relaxed)
		|| g_cfThrowEpoch != g_feedbackQueueEpoch.load(std::memory_order_relaxed)
		|| g_cfThrowLocal != g_dbgLocalEnt.load(std::memory_order_relaxed)) return false;
	return true;
}

static void CfThrowVoiceEmit(int kind) {
	if (g_cfThrowEvidence.consumed || g_cfThrowEvidence.activeEmitted) return;
	char sample[96]{};
	if (DlcPickSound(&g_cfThrowFx[kind - 1], sample, sizeof(sample)))
		g_cfThrowEvidence.activeEmitted = EngEmitLocalSfx(NormSoundSample(sample),
			static_cast<float>(g_optSfxVol) / 100.f);
}

// The sentence route can bypass EmitSound. Suppress its stock line only after
// the matching local throw has already emitted the replacement.
bool CfThrowVoiceMuteVanilla(int emitter, int speaker, const char* sample, int flags) {
	if (!CfThrowVoiceCanReplace() || !g_cfThrowEvidence.activeEmitted) return false;
	if (!g_cfThrowEvidence.candidate(sample, emitter, g_cfThrowLocal, speaker, flags, GetTickCount()))
		return false;
	g_cfThrowEvidence.consumed = true;
	return true;
}

bool CfThrowVoiceReplacement(int emitter, int speaker, const char* sample, int flags,
	char (&replacement)[96], float& volume) {
	if (volume <= 0.f || !CfThrowVoiceCanReplace() || g_cfThrowEvidence.activeEmitted) return false;
	const int kind = g_cfThrowEvidence.candidate(NormSoundSample(sample), emitter, g_cfThrowLocal, speaker, flags, GetTickCount());
	if (!kind || !g_cfThrowAvailable[kind - 1]
		|| !DlcPickSound(&g_cfThrowFx[kind - 1], replacement, sizeof(replacement))) return false;
	g_cfThrowEvidence.consumed = true;
	volume = static_cast<float>(g_optSfxVol) / 100.f;
	return true;
}

void ThrowNoticeHudClear() {
	g_throwNoticeUserId = 0;
	g_throwNoticeKind = 0;
	g_throwNoticeUntil = 0;
	g_throwNoticeName[0] = 0;
}

bool ThrowNoticeHudFlashActive(DWORD now) {
	return g_optThrowNoticeHud && g_throwNoticeUntil != 0 && now < g_throwNoticeUntil;
}

static void ThrowNoticeRecv(const void* data, void* entity, void* out) {
	const auto* value = static_cast<const RecvProxyDataPod*>(data);
	unsigned i = 0;
	for (; i < g_throwNoticePropCount; ++i)
		if (g_throwNoticeProps[i].prop == value->recvProp)
			break;
	if (i == g_throwNoticePropCount) {
		skmem::NoteFault((uintptr_t)_ReturnAddress());
		return;
	}
	g_throwNoticeProps[i].original(data, entity, out);
	if (!g_throwNoticeWanted.load(std::memory_order_acquire))
		return;
	int thrower = 0;
	memcpy(&thrower, out, sizeof(thrower));
	const int player = thrower & 0xfff;
	if (player < 1 || player > 32 || value->objectId <= 0 || value->objectId >= 2048)
		return;
	if (!TryAcquireSRWLockExclusive(&g_throwNoticeLock))
		return;
	if (!g_throwNoticeWanted.load(std::memory_order_acquire)) {
		ReleaseSRWLockExclusive(&g_throwNoticeLock);
		return;
	}
	if (g_throwNoticeQueued < _countof(g_throwNoticeQueue))
		g_throwNoticeQueue[g_throwNoticeQueued++] = {entity, value->objectId, thrower, GetTickCount()};
	ReleaseSRWLockExclusive(&g_throwNoticeLock);
}

static void ThrowNoticePatch(bool wanted) {
	if (g_throwNoticeHooksOn.load(std::memory_order_relaxed) == wanted)
		return;
	g_throwNoticeWanted.store(false, std::memory_order_release);
	for (unsigned i = 0; i < g_throwNoticePropCount; ++i) {
		auto& prop = g_throwNoticeProps[i];
		auto* slot = reinterpret_cast<PVOID volatile*>(prop.prop + 0x20);
		void* expected = wanted ? reinterpret_cast<void*>(prop.original) : reinterpret_cast<void*>(&ThrowNoticeRecv);
		void* replacement = wanted ? reinterpret_cast<void*>(&ThrowNoticeRecv) : reinterpret_cast<void*>(prop.original);
		if (InterlockedCompareExchangePointer(slot, replacement, expected) != expected)
			skmem::NoteFault((uintptr_t)_ReturnAddress());
	}
	g_throwNoticeHooksOn = wanted;
}

static void ThrowNoticeConfigure(bool wanted) {
	if (wanted == g_throwNoticeHooksOn.load(std::memory_order_relaxed))
		return;
	ThrowNoticePatch(wanted);
	AcquireSRWLockExclusive(&g_throwNoticeLock);
	g_throwNoticeQueued = 0;
	ReleaseSRWLockExclusive(&g_throwNoticeLock);
	memset(g_throwNoticeSeen, 0, sizeof(g_throwNoticeSeen));
	ThrowNoticeHudClear();
	g_throwNoticeWanted.store(wanted, std::memory_order_release);
}

void ThrowNoticeHudResetProjectiles() {
	AcquireSRWLockExclusive(&g_throwNoticeLock);
	g_throwNoticeQueued = 0;
	ReleaseSRWLockExclusive(&g_throwNoticeLock);
	memset(g_throwNoticeSeen, 0, sizeof(g_throwNoticeSeen));
}

void ThrowNoticeRestoreProxy() { ThrowNoticePatch(false); }

void ThrowNoticeOnClientClass(ClientClass* cc) {
	if (!cc || !cc->name || !cc->table)
		return;
	static const char* const projectileNames[] = {"CMolotovProjectile", "CPipeBombProjectile", "CVomitJarProjectile"};
	for (int k = 0; k < 3; ++k) {
		if (strcmp(cc->name, projectileNames[k]) != 0)
			continue;
		g_throwNoticeClasses[k] = cc;
		uint8_t* prop = FindRecvProp(cc->table, "m_hThrower");
		if (!prop)
			continue;
		unsigned n = 0;
		for (; n < g_throwNoticePropCount; ++n)
			if (g_throwNoticeProps[n].prop == prop)
				break;
		if (n == g_throwNoticePropCount && n < 3) {
			auto original = *reinterpret_cast<RecvVarProxyFn*>(prop + 0x20);
			if (IsExec(reinterpret_cast<void*>(original)))
				g_throwNoticeProps[g_throwNoticePropCount++] = {prop, original};
		}
		break;
	}
}

void ThrowNoticeHudPump() {
	const bool resources = CfThrowVoiceRefresh();
	const bool baseLive = SkeetoFeaturesOn() && g_run.load(std::memory_order_relaxed)
		&& g_paintInGame.load(std::memory_order_relaxed) && !g_paintLoading.load(std::memory_order_relaxed)
		&& !g_hudPostMissionQuiet;
	const bool wanted = ((g_optThrowNoticeHud && baseLive) || resources);
	ThrowNoticeConfigure(wanted);
	g_cfThrowHookWanted.store(resources, std::memory_order_release);
	const bool voiceReady = resources && (g_engineSoundInternalHooked.load(std::memory_order_acquire)
		|| g_engineSoundHooked || g_soundStartHooked.load(std::memory_order_acquire));
	const unsigned epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
	const int local = voiceReady ? g_dbgLocalEnt.load(std::memory_order_relaxed) : 0;
	if (!voiceReady || epoch != g_cfThrowEpoch || local != g_cfThrowLocal) {
		g_cfThrowEvidence = {};
		g_cfThrowPredictedHandle = 0;
		g_cfThrowEpoch = epoch;
		g_cfThrowLocal = local;
	}
	const bool previousReady = g_cfThrowVoiceReady.exchange(voiceReady, std::memory_order_acq_rel);
	if (previousReady != voiceReady && g_menuVisible && g_menuPage == kMenuPageHitFeedback)
		MenuMarkDirty();
	g_throwNoticeWanted.store(wanted, std::memory_order_release);
	if (voiceReady && local > 0) {
		void* pawn = nullptr;
		int handle = 0;
		const int kind = ClientUxLocalThrowableKind(&pawn, &handle);
		if (kind > 0 && g_cfThrowAvailable[kind - 1] && handle != g_cfThrowPredictedHandle
			&& ClientUxThrowAccepted(handle)) {
			g_cfThrowPredictedHandle = handle;
			g_cfThrowEvidence.note(kind, GetTickCount());
			if (g_soundStartHooked.load(std::memory_order_acquire)) CfThrowVoiceEmit(kind);
		}
	}
	if (!wanted) return;
	ThrowNoticeJob jobs[32];
	unsigned count = 0;
	if (!TryAcquireSRWLockExclusive(&g_throwNoticeLock))
		return;
	count = g_throwNoticeQueued;
	memcpy(jobs, g_throwNoticeQueue, count * sizeof(jobs[0]));
	g_throwNoticeQueued = 0;
	ReleaseSRWLockExclusive(&g_throwNoticeLock);
	const DWORD now = GetTickCount();
	for (unsigned i = 0; i < count; ++i) {
		const auto& job = jobs[i];
		if (now - job.at > 1000u)
			continue;
		void* current = EntGet(job.index);
		if (current != job.entity)
			continue;
		void* clientClass = EntClientClass(job.index);
		int kind = 0;
		if (!clientClass)
			continue;
		for (int k = 0; k < 3; ++k)
			if (clientClass == g_throwNoticeClasses[k]) {
				kind = k + 1;
				break;
			}
		if (!kind)
			continue;
		using RefFn = const unsigned long*(__thiscall*)(void*);
		auto ref = reinterpret_cast<RefFn>(VGet(job.entity, 2));
		unsigned long handle = 0;
		if (!ref || !IsExec(reinterpret_cast<void*>(ref)) || !skmem::Copy(&handle, ref(job.entity), sizeof(handle))
			|| !handle || handle == ~0ul || (handle & 0xfff) != unsigned(job.index))
			continue;
		if (g_throwNoticeSeen[job.index] == handle)
			continue;
		void* player = EntFromHandleStrict(job.thrower);
		const int playerIndex = job.thrower & 0xfff;
		int team = 0;
		PlayerInfo info{};
		if (!player || !EntRead(player, g_offTeam, &team) || team != 2
			|| !EngPlayerInfo(playerIndex, &info) || info.userid <= 0)
			continue;
		g_throwNoticeSeen[job.index] = handle;
		if (playerIndex == EngLocal()) {
			if (voiceReady && g_cfThrowAvailable[kind - 1] && now - job.at <= 650u)
				g_cfThrowEvidence.note(kind, job.at);
			continue;
		}
		if (!g_optThrowNoticeHud || g_hudPostMissionQuiet)
			continue;
		g_throwNoticeUserId = info.userid;
		g_throwNoticeKind = kind;
		g_throwNoticeUntil = SkeetoAnimationMs() + 5000u;
		int chars = MultiByteToWideChar(CP_UTF8, 0, info.name, -1, g_throwNoticeName, _countof(g_throwNoticeName));
		if (!chars) {
			MultiByteToWideChar(CP_UTF8, 0, info.name, 23, g_throwNoticeName, 23);
			g_throwNoticeName[23] = 0;
		}
	}
}

void ThrowNoticeHudPaint() {
	const bool own = g_menuVisible && !g_menuParked && g_menuPage == kMenuPageThrowNoticeHud;
	const bool peer = HudLayoutPeer(g_optThrowNoticeHud, kMenuPageThrowNoticeHud);
	if (!g_optThrowNoticeHud && !own)
		return;
	const DWORD now = SkeetoAnimationMs();
	const bool live = g_optThrowNoticeHud && now < g_throwNoticeUntil;
	if (!own && !live) {
		ThrowNoticeHudClear();
		if (!peer)
			return;
	}
	const bool preview = own || !live;
	if (!g_engine || !EngInGame() || EngDrawingLoading() || !MenuEnsureSurf())
		return;
	static SurfOwnedHudFont noticeFont;
	const int want = HudFontPx(20);
	const unsigned long font = SurfAcquireOwnedHudFont(noticeFont, want, 700,
		kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline);
	if (!font)
		return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 160 || sh < 120)
		return;
	const int drawKind = preview ? 1 : g_throwNoticeKind;
	const wchar_t* item = drawKind == 1 ? UiText(UiId::Text_d5d47924, L"燃烧瓶")
		: (drawKind == 2 ? UiText(UiId::Text_d4044787, L"土质炸弹") : UiText(UiId::Text_90970a77, L"胆汁瓶"));
	wchar_t text[96]{};
	if (preview || g_throwNoticeName[0])
		swprintf_s(text, 96, UiText(UiId::Text_d5993eeb, L"%s 投掷了 %s"),
			preview ? UiText(UiId::Text_5778ab6e, L"队友") : g_throwNoticeName, item);
	else
		swprintf_s(text, 96, UiText(UiId::Text_88a4f288, L"玩家 #%d 投掷了 %s"), g_throwNoticeUserId, item);
	const int padX = HudScalePx(18, 100), padY = HudScalePx(10, 100);
	const int tw = SurfTextWFont(font, text);
	const int panelW = tw + padX * 2 + HudScalePx(8, 100);
	const int panelH = noticeFont.linePx + padY * 2;
	int x = 0, y = 0;
	HudFinalizePos(&g_throwNoticeHudAbs, &g_throwNoticeHudOffX, &g_throwNoticeHudOffY,
		g_throwNoticeHudAlign, sw, sh, panelW, panelH, &x, &y);
	const int alpha = preview ? 255
		: ((now + 450u >= g_throwNoticeUntil) ? (int)((g_throwNoticeUntil - now) * 255u / 450u) : 255);
	const int a = alpha < 0 ? 0 : (alpha > 255 ? 255 : alpha);
	const int ar = drawKind == 1 ? 255 : (drawKind == 2 ? 100 : 180);
	const int ag = drawKind == 1 ? 150 : (drawKind == 2 ? 190 : 130);
	const int ab = drawKind == 1 ? 70 : (drawKind == 2 ? 255 : 255);
	SurfColor(12, 16, 24, a * 96 / 255);
	SurfFill(x, y, x + panelW, y + panelH);
	SurfColor(ar, ag, ab, a);
	SurfFill(x, y, x + HudScalePx(5, 100), y + panelH);
	SurfColor(255, 255, 255, a);
	SurfTextAt(font, x + padX + HudScalePx(5, 100), y + padY, RGB(235, 245, 255), text);
}

void ThrowNoticeHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_throwNoticeHudAbs, &g_throwNoticeHudOffX, &g_throwNoticeHudOffY, g_throwNoticeHudAlign, dx, dy);
}