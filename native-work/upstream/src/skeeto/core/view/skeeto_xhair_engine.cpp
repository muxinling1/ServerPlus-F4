#include "view/skeeto_xhair_engine.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "shared/skeeto_fcvar_bits.h"
#include "view/skeeto_xhair_palette.h"
#include "view/skeeto_xhair_style.h"

static int g_xhairHudMode = -1; // -1 = force re-apply engine cvars
static DWORD g_xhairHudAt = 0;
static bool g_xhairCvarsApplied = false;
static bool g_xhairEngineRingActive = false;
static bool g_xhairLegacyOwnedCvars = false;
static bool g_xhairCfOverride = false;
static bool g_xhairSuite = false;
static bool g_xhairLegacyRing = false, g_xhairLegacyCustom = false;
struct XhairUserCvars {
	bool valid;
	int enabled, alpha, red, green, blue, dynamic, circleMode, circleAlpha;
};
static XhairUserCvars g_xhairUserCvars{};

void XhairEngineUnlockCvars() {
	static bool s_done = false;
	if (s_done || !g_cvar) return;
	s_done = true;
	const int clear = kFCvarCheat | kFCvarHidden | kFCvarDevOnly;
	UnlockConCommand("cl_crosshair_circle_mode", clear, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_crosshair_circle_alpha", clear, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_crosshair_alpha", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_crosshair_red", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_crosshair_green", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_crosshair_blue", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("cl_crosshair_dynamic", 0, kFCvarClientCmdCanExecute);
	UnlockConCommand("crosshair", 0, kFCvarClientCmdCanExecute);
}

static void XhairSnapshotUserCvars() {
	g_xhairUserCvars.enabled = CvarGetIntRange("crosshair", 0, 1, -1);
	g_xhairUserCvars.alpha = CvarGetIntRange("cl_crosshair_alpha", 0, 255, -1);
	g_xhairUserCvars.red = CvarGetIntRange("cl_crosshair_red", 0, 255, -1);
	g_xhairUserCvars.green = CvarGetIntRange("cl_crosshair_green", 0, 255, -1);
	g_xhairUserCvars.blue = CvarGetIntRange("cl_crosshair_blue", 0, 255, -1);
	g_xhairUserCvars.dynamic = CvarGetIntRange("cl_crosshair_dynamic", 0, 1, -1);
	g_xhairUserCvars.circleMode = CvarGetIntRange("cl_crosshair_circle_mode", 0, 2, -1);
	g_xhairUserCvars.circleAlpha = CvarGetIntRange("cl_crosshair_circle_alpha", 0, 255, -1);
	g_xhairUserCvars.valid = true;
	Log("xhair snap user enabled=%d alpha=%d rgb=%d,%d,%d dyn=%d circle=%d/%d",
		g_xhairUserCvars.enabled, g_xhairUserCvars.alpha,
		g_xhairUserCvars.red, g_xhairUserCvars.green, g_xhairUserCvars.blue,
		g_xhairUserCvars.dynamic, g_xhairUserCvars.circleMode, g_xhairUserCvars.circleAlpha);
}

static void XhairRestoreUserCvars(bool restoreEnabled = true, bool restoreStyle = true) {
	if (!g_xhairUserCvars.valid) return;
	if (restoreEnabled && g_xhairUserCvars.enabled >= 0)
		CvarSetInt("crosshair", g_xhairUserCvars.enabled);
	if (!restoreStyle) return;
	if (g_xhairUserCvars.circleAlpha >= 0)
		CvarSetInt("cl_crosshair_circle_alpha", g_xhairUserCvars.circleAlpha);
	if (g_xhairUserCvars.circleMode >= 0)
		CvarSetInt("cl_crosshair_circle_mode", g_xhairUserCvars.circleMode);
	if (g_xhairUserCvars.alpha >= 0)
		CvarSetInt("cl_crosshair_alpha", g_xhairUserCvars.alpha);
	if (g_xhairUserCvars.red >= 0)
		CvarSetInt("cl_crosshair_red", g_xhairUserCvars.red);
	if (g_xhairUserCvars.green >= 0)
		CvarSetInt("cl_crosshair_green", g_xhairUserCvars.green);
	if (g_xhairUserCvars.blue >= 0)
		CvarSetInt("cl_crosshair_blue", g_xhairUserCvars.blue);
	if (g_xhairUserCvars.dynamic >= 0)
		CvarSetInt("cl_crosshair_dynamic", g_xhairUserCvars.dynamic);
	Log("xhair restore user cvars");
}

void XhairEngineSync(void* engine, bool wantRing, bool wantCustom, bool suite) {
	g_xhairSuite = suite;
	g_xhairLegacyRing = wantRing;
	g_xhairLegacyCustom = wantCustom;
	wantRing = wantRing && !g_xhairCfOverride;
	wantCustom = wantCustom || g_xhairCfOverride || suite;
	const DWORD now = GetTickCount();
	const int oldMode = g_xhairHudMode;
	const int mode = (wantRing ? 1 : 0) | (wantCustom ? 2 : 0)
		| (g_xhairSettings.ringColor << 4) | ((g_xhairSettings.ringMode & 3) << 12)
		| ((g_xhairSettings.ringAlpha & 127) << 16);
	if (mode == oldMode && (!wantCustom || now - g_xhairHudAt < 1500))
		return;
	if (!IfaceAlive(engine))
		return;
	g_xhairHudMode = mode;
	g_xhairHudAt = now;

	if (!wantCustom) {
		if (g_xhairCvarsApplied) {
			XhairRestoreUserCvars(true, g_xhairLegacyOwnedCvars);
			g_xhairLegacyOwnedCvars = false;
			g_xhairUserCvars.valid = false;
			g_xhairCvarsApplied = false;
		}
		g_xhairEngineRingActive = false;
		return;
	}
	XhairEngineUnlockCvars();
	if (!g_xhairCvarsApplied) {
		XhairSnapshotUserCvars();
		g_xhairCvarsApplied = true;
	}
	g_xhairLegacyOwnedCvars |= g_xhairLegacyCustom;
	if (!wantRing) {
		// Leaving the engine ring for an external/texture crosshair: restore its
		// color/dynamic settings once, then hide only the stock crosshair switch.
		if (g_xhairEngineRingActive) XhairRestoreUserCvars(!g_xhairCfOverride);
		g_xhairEngineRingActive = false;
		CvarSetInt("crosshair", 0);
		return;
	}
	const int ci = (g_xhairSettings.ringColor >= 0 && g_xhairSettings.ringColor < kXhairColorCount)
		? g_xhairSettings.ringColor : 1;
	const COLORREF rgb = kXhairColorRgb[ci];
	CvarSetInt("crosshair", 1);
	CvarSetInt("cl_crosshair_dynamic", 1);
	CvarSetInt("cl_crosshair_circle_mode", g_xhairSettings.ringMode);
	CvarSetInt("cl_crosshair_circle_alpha", XhairRingAlphaEngine());
	CvarSetInt("cl_crosshair_alpha", 0);
	CvarSetInt("cl_crosshair_red", (int)GetRValue(rgb));
	CvarSetInt("cl_crosshair_green", (int)GetGValue(rgb));
	CvarSetInt("cl_crosshair_blue", (int)GetBValue(rgb));
	g_xhairEngineRingActive = true;
}

void XhairEngineSetCfOverride(void* engine, bool active) {
	if (g_xhairCfOverride == active) return;
	g_xhairCfOverride = active;
	XhairEngineInvalidate();
	XhairEngineSync(engine, g_xhairLegacyRing, g_xhairLegacyCustom, g_xhairSuite);
}

bool XhairSuiteActive() {
	// Suite paint is independent of CF / other Skeeto sights; those keep drawing
	// from their own switches while the suite reticle remains available.
	return g_xhairSuite && g_xhairCvarsApplied;
}

bool XhairEngineHasOverride() {
	return g_xhairCvarsApplied;
}

void XhairEngineInvalidate() {
	g_xhairHudMode = -1;
}

void XhairEngineNoteDisabled() {
	g_xhairHudMode = 0;
}
