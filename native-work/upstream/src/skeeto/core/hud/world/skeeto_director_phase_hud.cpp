#include "clientux/listen/skeeto_listen_director.h"
#include "shared/skeeto_animation_clock.h"
#include "hud/world/skeeto_director_phase_hud.h"
#include "hud/world/skeeto_director_phase_hud_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_pages.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cstdint>

static void** g_dirTempoSlot = nullptr;
static bool g_dirTempoTried = false;
static int g_dirPhaseState = -1;
static DWORD g_dirPhaseSampleAt = 0;
static DWORD g_dirPhaseFlashBorn = 0;
static DWORD g_dirPhaseFlashUntil = 0;
static constexpr DWORD kDirPhaseFlashMs = 5000u;
static constexpr DWORD kDirPhaseFadeInMs = 100u;
static constexpr DWORD kDirPhaseFadeOutMs = 450u;

void DirectorPhaseHudReset() {
	g_dirPhaseState = -1;
	g_dirPhaseSampleAt = 0;
	g_dirPhaseFlashBorn = 0;
	g_dirPhaseFlashUntil = 0;
}

bool DirectorPhaseHudFlashActive() {
	return g_dirPhaseFlashUntil && SkeetoAnimationMs() < g_dirPhaseFlashUntil;
}

void ClampDirectorPhaseHud() {
	ClampHud6(&g_dirPhaseHudAlign, &g_dirPhaseHudOffX, &g_dirPhaseHudOffY, &g_dirPhaseHudFont, g_dirPhaseHudAbs);
	g_dirPhaseHudScale = HudClampScale(g_dirPhaseHudScale);
	if (g_dirPhaseHudMode < 1) g_dirPhaseHudMode = 1;
	if (g_dirPhaseHudMode > 2) g_dirPhaseHudMode = 2;
}

void DirectorPhaseHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_dirPhaseHudAbs, &g_dirPhaseHudOffX, &g_dirPhaseHudOffY, g_dirPhaseHudAlign, dx, dy);
}

void DirectorPhaseHudSample() {
	if (!g_optDirectorPhaseHud || !g_engine || !EngInGame() || EngDrawingLoading()) return;
	const DWORD now = SkeetoAnimationMs();
	// Director tempo is a coarse state machine. Sampling it at 20 Hz keeps the
	// transition HUD immediate while avoiding repeated pointer-chain reads at
	// the monitor refresh rate.
	if (g_dirPhaseSampleAt && now - g_dirPhaseSampleAt < 50u) return;
	g_dirPhaseSampleAt = now;
	int next = 0;
	if (!DirectorTempoRead(&next)) {
		if (g_dirPhaseState >= 0)
			DirectorPhaseHudReset();
		return;
	}
	if (next == g_dirPhaseState) return;
	const bool baseline = g_dirPhaseState < 0;
	g_dirPhaseState = next;
	if (baseline) return;
	g_dirPhaseFlashBorn = now;
	g_dirPhaseFlashUntil = now + kDirPhaseFlashMs;
}

void DirectorPhaseHudPaint() {
	const bool preview = HudMenuPage(kMenuPageDirectorPhaseHud);
	if (!HudWantsDraw(g_optDirectorPhaseHud, kMenuPageDirectorPhaseHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	DirectorPhaseHudSample();
	const DWORD now = SkeetoAnimationMs();
	const bool always = g_dirPhaseHudMode == 2;
	const bool flashing = g_dirPhaseFlashUntil && now < g_dirPhaseFlashUntil;
	const bool peerSnap = HudLayoutPeer(g_optDirectorPhaseHud, kMenuPageDirectorPhaseHud)
		&& !always && (!flashing || g_dirPhaseState < 0);
	if (!preview && !always && !flashing && !peerSnap) return;
	if (!preview && !peerSnap && g_dirPhaseState < 0) return;
	// Flash mode spends almost all of its time inactive; only touch Surface and
	// font caches after deciding that this Paint will actually draw.
	if (!MenuEnsureSurf()) return;
	ClampDirectorPhaseHud();
	const int want = HudFontPx(g_dirPhaseHudFont);
	if (!g_dirPhaseFontId || g_dirPhaseFontTall != want) {
		static SurfOwnedHudFont phaseFont;
		g_dirPhaseFontId = SurfAcquireOwnedHudFont(phaseFont, want, 900, kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline);
		g_dirPhaseFontTall = want;
	}
	if (!g_dirPhaseFontId) return;
	const bool hold = preview || peerSnap;
	const int state = hold ? 0 : g_dirPhaseState;
	const wchar_t* text = DirectorTempoName(state);
	const COLORREF accent = DirectorTempoColor(state);
	int alpha = 255;
	if (!hold && !always) {
		const DWORD elapsed = now - g_dirPhaseFlashBorn;
		if (elapsed < kDirPhaseFadeInMs)
			alpha = (int)(elapsed * 255u / kDirPhaseFadeInMs);
		else if (elapsed + kDirPhaseFadeOutMs > kDirPhaseFlashMs)
			alpha = (int)((kDirPhaseFlashMs - elapsed) * 255u / kDirPhaseFadeOutMs);
		if (alpha < 12) return;
	}
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int sc = g_dirPhaseHudScale;
	const int textW = SurfTextWFont(g_dirPhaseFontId, text);
	const int textH = g_dirPhaseFontTall + 2;
	const int wing = HudScalePx(10, sc);
	const int padX = HudScalePx(18, sc);
	const int padY = HudScalePx(8, sc);
	const int panelW = textW + padX * 2 + wing * 2;
	const int panelH = textH + padY * 2;
	int x = 0, y = 0;
	HudFinalizePos(&g_dirPhaseHudAbs, &g_dirPhaseHudOffX, &g_dirPhaseHudOffY,
		g_dirPhaseHudAlign, sw, sh, panelW, panelH, &x, &y);
	const int r = GetRValue(accent), g = GetGValue(accent), b = GetBValue(accent);
	HudPanelShadow(x, y, panelW, panelH);
	SurfColor(7, 11, 18, alpha * 118 / 255);
	SurfFill(x + wing, y, x + panelW - wing, y + panelH);
	SurfColor(r, g, b, alpha * 210 / 255);
	SurfFill(x, y + panelH / 2 - 2, x + wing + 4, y + panelH / 2 + 2);
	SurfFill(x + panelW - wing - 4, y + panelH / 2 - 2, x + panelW, y + panelH / 2 + 2);
	SurfFill(x + wing, y + panelH - 3, x + panelW - wing, y + panelH);
	HudCornerBrackets(x + wing, y, panelW - wing * 2, panelH, HudScalePx(8, sc), accent, alpha * 135 / 255);
	SurfTextAt(g_dirPhaseFontId, x + (panelW - textW) / 2, y + padY,
		RGB(240, 246, 250), text);
}

bool DirectorTempoRead(int* outTempo) {
	if (!outTempo) return false;
	if (!g_dirTempoTried) {
		g_dirTempoTried = true;
		const uintptr_t hit = FindPat("client.dll",
			"A1 ?? ?? ?? ?? 89 7D F8 C7 45 F4 ?? ?? ?? ?? 85 C0 74 34 8B 80 EC 10 00 00 83 F8 03");
		if (hit && PtrCommitted((void*)hit) && PtrCommitted((void*)(hit + 4))) {
			const uintptr_t slotVa = *(uint32_t*)(hit + 1);
			if (slotVa && PtrCommitted((void*)slotVa))
				g_dirTempoSlot = (void**)slotVa;
		}
		if (g_dirTempoSlot)
			Log("director tempo: slot=%p", (void*)g_dirTempoSlot);
		else
			Log("director tempo: client pattern missing; phase labels disabled");
	}
	if (!g_dirTempoSlot || !PtrCommitted(g_dirTempoSlot)) return false;
	void* dir = *g_dirTempoSlot;
	if (!dir || !IfaceAlive(dir)) return false;
	int* p = (int*)((uint8_t*)dir + 0x10EC);
	if (!PtrCommitted(p)) return false;
	const int tempo = *p;
	if (tempo < 0 || tempo > 3) return false;
	*outTempo = tempo;
	return true;
}


void DirectorPhaseHudInvalidateFont() {
	g_dirPhaseFontId = 0;
	g_dirPhaseFontTall = 0;
}

void DirectorPhaseSettingsResetDefaults() {
	g_optDirectorPhaseHud = false;
	g_dirPhaseHudMode = 1;
	DirectorPhaseHudResetPos();
	DirectorPhaseHudReset();
}

static void DirectorPhaseSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"director_phase_hud=%d\n"
		"director_phase_hud_abs=%d\n"
		"director_phase_hud_align=%d\n"
		"director_phase_hud_offset_x=%d\n"
		"director_phase_hud_offset_y=%d\n"
		"director_phase_hud_font=%d\n"
		"director_phase_hud_scale=%d\n"
		"director_phase_hud_mode=%d\n",
		g_optDirectorPhaseHud ? 1 : 0,
		g_dirPhaseHudAbs ? 1 : 0,
		g_dirPhaseHudAlign,
		g_dirPhaseHudOffX,
		g_dirPhaseHudOffY,
		g_dirPhaseHudFont,
		g_dirPhaseHudScale,
		g_dirPhaseHudMode);
}
static void DirectorPhaseSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "director_phase_hud") && sscanf(value, "%d", &v) == 1)
		g_optDirectorPhaseHud = v != 0;
	else if (!_stricmp(key, "director_phase_hud_mode") && sscanf(value, "%d", &v) == 1)
		g_dirPhaseHudMode = (v == 2) ? 2 : 1;
	else if (!_stricmp(key, "director_phase_hud_abs") && sscanf(value, "%d", &v) == 1)
		g_dirPhaseHudAbs = v != 0;
	else if (!_stricmp(key, "director_phase_hud_align") && sscanf(value, "%d", &v) == 1)
		g_dirPhaseHudAlign = v;
	else if (!_stricmp(key, "director_phase_hud_offset_x") && sscanf(value, "%d", &v) == 1)
		g_dirPhaseHudOffX = v;
	else if (!_stricmp(key, "director_phase_hud_offset_y") && sscanf(value, "%d", &v) == 1)
		g_dirPhaseHudOffY = v;
	else if (!_stricmp(key, "director_phase_hud_font") && sscanf(value, "%d", &v) == 1)
		g_dirPhaseHudFont = v;
	else if (!_stricmp(key, "director_phase_hud_scale") && sscanf(value, "%d", &v) == 1)
		g_dirPhaseHudScale = v;
}
struct DirectorPhaseSettingsReg {
	DirectorPhaseSettingsReg() {
		SkeetoSettingsRegister({ "director_phase_hud", &DirectorPhaseSettingsSave, &DirectorPhaseSettingsLoad });
	}
};
static DirectorPhaseSettingsReg g_directorPhaseSettingsReg;
