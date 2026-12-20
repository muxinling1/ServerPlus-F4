#include "clientux/system/skeeto_laser_round.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_recv_proxy.h"
#include "shared/skeeto_render_effects.h"
#include "bus/helpers/skeeto_surf_helpers.h"

#include <cstring>
#include <intrin.h>

static std::atomic<int> g_laserRoundOp{0};
static std::atomic<unsigned> g_laserRoundGen{0};
static unsigned g_laserRoundSeen = 0;
static int g_laserRoundPhase = 0;
static int g_laserRoundCursor = 1;
static DWORD g_laserRoundArmAt = 0;
static bool g_laserRoundInGame = false;
static uint8_t* g_laserModelProp = nullptr;
static ClientClass* g_laserUpgradeClass = nullptr; // Immutable netvar metadata, like throwable classes.
static RecvVarProxyFn g_laserModelOriginal = nullptr;
static std::atomic<bool> g_laserModelHooked{false}, g_laserModelWanted{false}, g_laserPendingAny{false};
static std::atomic<int> g_laserModelKey{-1};
static std::atomic<unsigned> g_laserPending[64]{}; // 2048 entity bits, no pointers or growing queue.

static DWORD g_laserRoundShowUntil = 0;
static bool g_optLaserRoundNotice = false;
static bool g_laserRoundHudAbs = false;
static int g_laserRoundHudAlign = 4;
static int g_laserRoundHudOffX = 0;
static int g_laserRoundHudOffY = 68;
static int g_laserRoundHudFont = 22;
static int g_laserRoundHudScale = 100;

void LaserRoundSetUpgradeClass(ClientClass* clientClass) {
	g_laserUpgradeClass = clientClass;
}

bool LaserRoundIsUpgradeClass(const ClientClass* clientClass) {
	return g_laserUpgradeClass && clientClass == g_laserUpgradeClass;
}

void LaserRoundResolveModelProxy(RecvTable* table) {
	g_laserModelProp = FindRecvProp(table, "m_nModelIndex");
	if (g_laserModelProp) {
		auto original = *reinterpret_cast<RecvVarProxyFn*>(g_laserModelProp + 0x20);
		if (IsExec(reinterpret_cast<void*>(original))) g_laserModelOriginal = original;
		else g_laserModelProp = nullptr;
	}
}

bool LaserRoundNoticeEnabled() { return g_optLaserRoundNotice; }
bool LaserRoundNoticePending() { return g_optLaserRoundNotice && g_laserRoundShowUntil; }

void LaserRoundSetEnabled(bool enabled) {
	g_optLaserRoundNotice = enabled;
	if (enabled) LaserRoundRequestArm();
	else LaserRoundRequestClear();
}

LaserRoundHudMenuState LaserRoundMenuState() {
	return {g_laserRoundHudFont, g_laserRoundHudScale, g_laserRoundHudOffX, g_laserRoundHudOffY};
}

void LaserRoundSetHudFont(int font) { g_laserRoundHudFont = font; }
void LaserRoundSetHudScale(int scale) { g_laserRoundHudScale = scale; }

void LaserRoundResetSettings() {
	g_optLaserRoundNotice = false;
	LaserRoundHudResetPos();
	g_laserRoundHudFont = 22;
	g_laserRoundHudScale = 100;
}

void LaserRoundSaveSettings(FILE* f) {
	fprintf(f,
		"laser_round_notice=%d\n"
		"laser_round_hud_abs=%d\n"
		"laser_round_hud_align=%d\n"
		"laser_round_hud_offset_x=%d\n"
		"laser_round_hud_offset_y=%d\n"
		"laser_round_hud_font=%d\n"
		"laser_round_hud_scale=%d\n",
		g_optLaserRoundNotice ? 1 : 0,
		g_laserRoundHudAbs ? 1 : 0,
		g_laserRoundHudAlign,
		g_laserRoundHudOffX,
		g_laserRoundHudOffY,
		g_laserRoundHudFont,
		g_laserRoundHudScale);
}

static void LaserRoundSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!strcmp(key, "laser_round_notice") && sscanf(value, "%d", &v) == 1)
		g_optLaserRoundNotice = v != 0;
	else if (!strcmp(key, "laser_round_hud_abs") && sscanf(value, "%d", &v) == 1)
		g_laserRoundHudAbs = v != 0;
	else if (!strcmp(key, "laser_round_hud_align") && sscanf(value, "%d", &v) == 1)
		g_laserRoundHudAlign = v;
	else if (!strcmp(key, "laser_round_hud_offset_x") && sscanf(value, "%d", &v) == 1)
		g_laserRoundHudOffX = v;
	else if (!strcmp(key, "laser_round_hud_offset_y") && sscanf(value, "%d", &v) == 1)
		g_laserRoundHudOffY = v;
	else if (!strcmp(key, "laser_round_hud_font") && sscanf(value, "%d", &v) == 1)
		g_laserRoundHudFont = v;
	else if (!strcmp(key, "laser_round_hud_scale") && sscanf(value, "%d", &v) == 1)
		g_laserRoundHudScale = v;
}

bool LaserRoundLoadSetting(const char* line) {
	const char* eq = strchr(line, '=');
	if (!eq || eq <= line) return false;
	char key[64];
	const size_t n = (size_t)(eq - line);
	if (n >= sizeof(key)) return false;
	memcpy(key, line, n);
	key[n] = 0;
	if (strcmp(key, "laser_round_notice") && strcmp(key, "laser_round_hud_abs")
		&& strcmp(key, "laser_round_hud_align") && strcmp(key, "laser_round_hud_offset_x")
		&& strcmp(key, "laser_round_hud_offset_y") && strcmp(key, "laser_round_hud_font")
		&& strcmp(key, "laser_round_hud_scale"))
		return false;
	LaserRoundSettingsLoad(key, eq + 1);
	return true;
}

struct LaserRoundSettingsReg {
	LaserRoundSettingsReg() {
		SkeetoSettingsRegister({ "laser_round", &LaserRoundSaveSettings, &LaserRoundSettingsLoad, &LaserRoundResetSettings });
	}
};
static LaserRoundSettingsReg g_laserRoundSettingsReg;

// Model Recv calls the native proxy first and publishes only a candidate index.
// Paint owns the chapter scan, title cache, and hook installation/restoration.
int LaserRoundModelKey() {
    // Supported engine VModelInfoClient004 slot2 -> modelprecache FindStringIndex;
    // x86 engine 8a6d4680...ba86, 101b0440 -> 100906c0, thiscall int(const char*).
    void* info = GetIface("engine.dll","VModelInfoClient004");
    if (!info) return -1;
    using Fn = int(__thiscall*)(void*,const char*);
    auto fn = reinterpret_cast<Fn>(VGet(info,2));
    return fn && IsExec(reinterpret_cast<void*>(fn)) ? fn(info,"models/w_models/weapons/w_laser_sights.mdl") : -1;
}

static bool LaserRoundLiveSight(int index) {
	ClientClass* cc = EntClientClass(index);
	if (!cc || cc != g_laserUpgradeClass) return false;
	void* entity = EntGet(index);
	if (!entity) return false;
	short model = 0;
	int effects = 0;
	unsigned owner = 0;
	if (!EntRead(entity, g_offModelIndex, &model)
		|| !EntRead(entity, g_offEffects, &effects)
		|| !EntRead(entity, g_offOwnerEntity, &owner))
		return false;
	const bool laser = (model & 0xffff) == g_laserModelKey.load(std::memory_order_relaxed);
	if ((effects & kEfNoDraw) || (owner != 0 && owner != ~0u)) return false;
	return laser;
}

static void LaserRoundPost(int op) {
	g_laserRoundOp.store(op, std::memory_order_relaxed);
	g_laserRoundGen.fetch_add(1, std::memory_order_release);
}

void LaserRoundRequestArm() { LaserRoundPost(1); }
void LaserRoundRequestClear() { LaserRoundPost(2); }

void LaserRoundHudResetPos() {
	g_laserRoundHudAbs = false;
	g_laserRoundHudAlign = 4;
	g_laserRoundHudOffX = 0;
	g_laserRoundHudOffY = 68;
}

void ClampLaserRoundHud() {
	ClampHud6(&g_laserRoundHudAlign, &g_laserRoundHudOffX, &g_laserRoundHudOffY,
		&g_laserRoundHudFont, g_laserRoundHudAbs);
	g_laserRoundHudScale = HudClampScale(g_laserRoundHudScale);
}

void LaserRoundHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_laserRoundHudAbs, &g_laserRoundHudOffX, &g_laserRoundHudOffY,
		g_laserRoundHudAlign, dx, dy);
}

static void LaserRoundModelRecv(const void* data, void* entity, void* out) {
    g_laserModelOriginal(data,entity,out);
    if (!g_laserModelWanted.load(std::memory_order_acquire)) return;
    const auto* value = static_cast<const RecvProxyDataPod*>(data);
    if ((value->valueInt & 0xffff) != g_laserModelKey.load(std::memory_order_relaxed)) return;
    const int index = value->objectId;
    if (index <= 0 || index >= 2048) return;
    g_laserPending[index >> 5].fetch_or(1u << (index & 31),std::memory_order_relaxed);
    g_laserPendingAny.store(true,std::memory_order_release);
}

static void LaserRoundPatch(bool wanted) {
    if (wanted == g_laserModelHooked.load(std::memory_order_relaxed)) return;
    g_laserModelWanted.store(false,std::memory_order_release);
    if (!g_laserModelProp || !g_laserModelOriginal) return;
    auto* slot = reinterpret_cast<PVOID volatile*>(g_laserModelProp + 0x20);
    void* expected = wanted ? reinterpret_cast<void*>(g_laserModelOriginal) : reinterpret_cast<void*>(&LaserRoundModelRecv);
    void* replacement = wanted ? reinterpret_cast<void*>(&LaserRoundModelRecv) : reinterpret_cast<void*>(g_laserModelOriginal);
    if (InterlockedCompareExchangePointer(slot,replacement,expected) == expected) g_laserModelHooked.store(wanted);
    else {
        skmem::NoteFault((uintptr_t)_ReturnAddress());
        g_laserModelHooked.store(false); // A foreign slot is no longer ours to restore.
    }
    if (wanted && g_laserModelHooked.load()) g_laserModelWanted.store(true,std::memory_order_release);
}

void LaserRoundRestoreProxy() { LaserRoundPatch(false); }

void LaserRoundNoticePaint(int page) {
	const bool preview = HudMenuPage(page)
		|| HudLayoutPeer(g_optLaserRoundNotice, page);
	const DWORD now = GetTickCount();
	const bool live = g_optLaserRoundNotice && g_laserRoundShowUntil
		&& (LONG)(now - g_laserRoundShowUntil) < 0;
	if (!preview && !live) return;
	if (!preview && g_optPauseSampling) return;
	if (!MenuEnsureSurf()) return;
	ClampLaserRoundHud();
	const int sc = g_laserRoundHudScale;
	const int tall = HudScalePx(g_laserRoundHudFont, sc);
	static SurfOwnedHudFont laserRoundFont;
	const unsigned long font = SurfAcquireOwnedHudFont(laserRoundFont, tall, 700, kFontFlagAntiAlias | kFontFlagDropShadow);
	if (!font) return;
	static wchar_t text[64]{};
	static int textWidth = 0, previousTall = 0, previousScale = 0, previousEpoch = 0;
	static unsigned long previousFont = 0;
	static bool previousEnglish = false;
	const bool english = g_uiEnglish.load(std::memory_order_relaxed);
	if (font != previousFont || tall != previousTall || sc != previousScale
		|| english != previousEnglish || previousEpoch != laserRoundFont.epoch) {
		previousEpoch = laserRoundFont.epoch;
		previousFont = font;
		previousTall = tall;
		previousScale = sc;
		previousEnglish = english;
		swprintf_s(text, L"%s", UiText(UiId::LaserRoundNoticeText, L"此为红点局，请把握机会"));
		textWidth = SurfTextWFont(font, text);
	}
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 8 || sh < 8) return;
	const int mark = HudScalePx(10, sc);
	const int padX = HudScalePx(16, sc);
	const int padY = HudScalePx(9, sc);
	const int width = textWidth + padX * 2 + mark + HudScalePx(8, sc);
	const int height = laserRoundFont.linePx + padY * 2;
	int x = 0, y = 0;
	HudFinalizePos(&g_laserRoundHudAbs, &g_laserRoundHudOffX, &g_laserRoundHudOffY,
		g_laserRoundHudAlign, sw, sh, width, height, &x, &y);
	const COLORREF accent = RGB(232, 64, 72);
	HudPanelShadow(x, y, width, height);
	HudGlassBody(x, y, width, height);
	HudTopAccent(x, y, width, accent, 2);
	HudCornerBrackets(x, y, width, height, HudScalePx(7, sc), accent, 180);
	const int mx = x + HudScalePx(10, sc);
	const int my = y + (height - mark) / 2;
	SurfColor(232, 64, 72, 230);
	SurfFill(mx, my + mark / 2 - 1, mx + mark, my + mark / 2 + 1);
	SurfFill(mx + mark / 2 - 1, my, mx + mark / 2 + 1, my + mark);
	SurfTextAt(font, x + padX + mark, y + padY, RGB(255, 244, 242), text);
}

static void LaserRoundApplyCommand() {
	const unsigned gen = g_laserRoundGen.load(std::memory_order_acquire);
	if (gen == g_laserRoundSeen) return;
	const int op = g_laserRoundOp.load(std::memory_order_relaxed);
	g_laserRoundSeen = gen;
	LaserRoundPatch(false);
	for (auto& word : g_laserPending) word.store(0,std::memory_order_relaxed);
	g_laserPendingAny.store(false,std::memory_order_relaxed);
	g_laserModelKey.store(-1,std::memory_order_relaxed);
	g_laserRoundPhase = 0;
	g_laserRoundCursor = 1;
	g_laserRoundArmAt = 0;
	g_laserRoundShowUntil = 0;
	if (op == 1) {
        g_laserModelKey.store(LaserRoundModelKey(),std::memory_order_relaxed);
        if (g_laserModelKey.load() <= 0) return;
        LaserRoundPatch(true);
        if (g_laserModelHooked.load()) g_laserRoundPhase = 1; // one baseline sweep, then recv only
    }
}

void LaserRoundNoticeTick() {
    if (!g_optLaserRoundNotice || !g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) {
        LaserRoundPatch(false);
        g_laserRoundInGame = false; g_laserRoundPhase = 0; g_laserRoundShowUntil = 0; return;
    }
    if (!g_engine || !g_entlist || !g_paintInGame.load(std::memory_order_relaxed)
        || g_paintLoading.load(std::memory_order_relaxed)) {
        LaserRoundPatch(false);
        g_laserRoundInGame = false; g_laserRoundPhase = 0; g_laserRoundShowUntil = 0; return;
    }
    // round_start may precede listener readiness or a late join. First usable
    // Paint arms the chapter independently; normal round boundaries still reset.
    if (!g_laserRoundInGame) { g_laserRoundInGame = true; LaserRoundPost(1); }
	LaserRoundApplyCommand();
	const DWORD now = GetTickCount();
	if (g_laserRoundShowUntil) {
		if ((LONG)(now - g_laserRoundShowUntil) >= 0)
			g_laserRoundShowUntil = 0;
		else
			return;
	}
	if (g_optPauseSampling || g_laserRoundPhase == 0) return;
	if (!g_laserRoundArmAt) g_laserRoundArmAt = now;
	if ((LONG)(now - g_laserRoundArmAt) < 300) return;
    // After one complete baseline sweep there is no repeated entity-table walk.
    // Only network-notified candidate indices are checked, <=32 per Paint.
    if (g_laserPendingAny.exchange(false,std::memory_order_acq_rel)) {
        unsigned checked = 0;
        for (unsigned w = 0; w < 64; ++w) {
            unsigned bits = g_laserPending[w].exchange(0,std::memory_order_acq_rel);
            while (bits) {
                unsigned bit = 0; _BitScanForward(reinterpret_cast<unsigned long*>(&bit),bits);
                bits &= bits - 1;
                if (LaserRoundLiveSight(int(w * 32 + bit))) {
                    g_laserRoundPhase = 0; g_laserRoundShowUntil = now + 10000;
                    LaserRoundPatch(false); return;
                }
                if (++checked == 32) {
                    if (bits) g_laserPending[w].fetch_or(bits,std::memory_order_relaxed);
                    g_laserPendingAny.store(true,std::memory_order_release);return;
                }
            }
        }
    }
	if (g_laserRoundPhase != 1) return;
	if (g_offModelIndex < 0 || g_offEffects < 0 || g_offOwnerEntity < 0) return;
	static LARGE_INTEGER freq{};
	if (freq.QuadPart <= 0 && !QueryPerformanceFrequency(&freq)) return;
	if (freq.QuadPart <= 0) return;
	LARGE_INTEGER begin{};
	if (!QueryPerformanceCounter(&begin)) return;
	const LONGLONG budget = freq.QuadPart / 5000;
	int highest = EntHighestIndex();
	if (highest > 2047) highest = 2047;
	int steps = 0;
	while (g_laserRoundCursor <= highest) {
		const int index = g_laserRoundCursor++;
		if (LaserRoundLiveSight(index)) {
			g_laserRoundPhase = 0;
			g_laserRoundShowUntil = now + 10000;
			LaserRoundPatch(false);
			return;
		}
		if (++steps >= 128) return;
		if ((steps & 7) == 0) {
			LARGE_INTEGER cur{};
			if (!QueryPerformanceCounter(&cur) || cur.QuadPart - begin.QuadPart >= budget)
				return;
		}
	}
	g_laserRoundPhase = 2; // passive network wait; no timer or repeat sweep
}
