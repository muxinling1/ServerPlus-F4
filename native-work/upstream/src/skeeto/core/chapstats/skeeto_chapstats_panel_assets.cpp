#include "chapstats/skeeto_chapstats_panel_assets.h"

#include "bus/helpers/skeeto_surf_helpers.h"
#include "chapstats/skeeto_chapstats_panel.h"
#include "settings/skeeto_chapstats_settings.h"
#include "hud/satellite/skeeto_hud.h"
#include "tab/skeeto_tab_avatar.h"

static DWORD g_csWarmSnapAt = 0;
static int g_csWarmLayout = -1, g_csWarmScale = -1, g_csWarmRows = -1;
static int g_csWarmRes = -1, g_csWarmRawPct = -1, g_csWarmEpoch = -1;
static ChapStatsPanelFonts g_csFonts{};
static int g_csFontEpoch = -1;
void ChapStatsResetPanelWarmup() {
	g_csWarmSnapAt = 0;
	g_csWarmLayout = g_csWarmScale = g_csWarmRows = -1;
	g_csWarmRes = g_csWarmRawPct = g_csWarmEpoch = -1;
}

const ChapStatsPanelFonts& ChapStatsPanelFontCache() {
	return g_csFonts;
}

// allowCreate=false (not in game / loading): reuse the cached set even if the
// quiet-band scale wants a slightly different px. Returning false blanked the
// whole panel for the entire load after a one-step shrink.
bool ChapStatsEnsureFonts(int sc, bool allowCreate) {
	const int pxT = HudScalePxPanel(21, sc, g_chapStatsSettings.resScale);
	const int pxN = HudScalePxPanel(16, sc, g_chapStatsSettings.resScale);
	const int pxS = HudScalePxPanel(12, sc, g_chapStatsSettings.resScale);
	if (g_csFonts.title && g_csFonts.name && g_csFonts.number && g_csFonts.smallId
		&& g_csFontEpoch == SurfUiFontEpoch()) {
		if (g_csFonts.titlePx == pxT && g_csFonts.namePx == pxN && g_csFonts.smallPx == pxS)
			return true;
		if (!allowCreate)
			return true;
	}
	if (!allowCreate) return false;
	const int fl = kFontFlagAntiAlias | kFontFlagDropShadow;
	static SurfOwnedHudFont titleFont;
	g_csFonts.title = SurfAcquireOwnedHudFont(titleFont, pxT, 800, fl);
	static SurfOwnedHudFont nameFont;
	g_csFonts.name = SurfAcquireOwnedHudFont(nameFont, pxN, 600, fl);
	static SurfOwnedHudFont numberFont;
	g_csFonts.number = SurfAcquireOwnedHudFont(numberFont, pxN, 800, fl);
	static SurfOwnedHudFont smallIdFont;
	g_csFonts.smallId = SurfAcquireOwnedHudFont(smallIdFont, pxS, 700, fl);
	g_csFonts.titlePx = pxT;
	g_csFonts.namePx = pxN;
	g_csFonts.smallPx = pxS;
	g_csFontEpoch = SurfUiFontEpoch();
	return g_csFonts.name && g_csFonts.smallId && g_csFonts.number;
}

// Quiet-band scale (stock header 0..60 and tip bar r65 of 480). Used at freeze so
// fonts exist before IsDrawingLoadingImage.
static int ChapStatsQuietScale(int sw, int sh, int designW, int designH, int maxWidthPct) {
	const int bandTop = sh * 60 / 480 + sh / 60;
	const int bandBot = sh * 415 / 480 - sh / 60;
	int sc = HudClampScale(g_chapStatsSettings.scale);
	const int maxW = sw * maxWidthPct / 100;
	const int maxH = bandBot - bandTop;
	const int wantW = HudScalePxPanel(designW, sc, g_chapStatsSettings.resScale);
	if (wantW > maxW && wantW > 0) sc = sc * maxW / wantW;
	const int wantH = HudScalePxPanel(designH > 0 ? designH : 280, sc, g_chapStatsSettings.resScale);
	if (wantH > maxH && maxH > 0 && wantH > 0) sc = sc * maxH / wantH;
	const int fit = sc;
	sc = HudClampScale(sc);
	if (sc > fit && sc - kHudScaleStep >= kHudScaleMin) sc -= kHudScaleStep;
	return sc;
}

static void ChapStatsWarmDesign(int* designW, int* designH, int* maxWidthPct) {
	const ChapStatsSet& frozenRecords = ChapStatsFrozenRecords();
	if (!designW || !designH || !maxWidthPct) return;
	const int n = (frozenRecords.n >= 0 && frozenRecords.n <= kCsRecMax) ? frozenRecords.n : 0;
	const int total = n; // FreezeData snapshots only present survivor rows.
	const int maxRows = g_chapStatsSettings.maxRows <= 4 ? 4 : (g_chapStatsSettings.maxRows <= 8 ? 8 : (g_chapStatsSettings.maxRows <= 12 ? 12 : 16));
	const int shown = total < maxRows ? total : maxRows;
	const int count = shown > 0 ? shown : 1;
	const int more = total - shown;
	if (g_chapStatsSettings.layout == 1) {
		const int cardW = count < 4 ? 220 : (count <= 8 ? 180 : 118);
		const int cardH = 508;
		*designW = count * cardW + (count > 1 ? (count - 1) * 14 : 0);
		*designH = 52 + cardH + (more > 0 ? 22 : 8);
		*maxWidthPct = 96;
		return;
	}
	if (g_chapStatsSettings.layout == 3) {
		const int cols = count < 4 ? count : 4;
		const int rows = (count + cols - 1) / cols;
		const int cardW = count < 4 ? 350 : (count <= 8 ? 320 : 294);
		const int cardH = rows >= 3 ? 162 : (rows == 2 ? 188 : 220);
		*designW = cols * cardW + (cols - 1) * 12 + 24;
		*designH = 72 + rows * cardH + (rows - 1) * 10 + (more > 0 ? 24 : 12);
		*maxWidthPct = 94;
		return;
	}
	const int tier = shown < 4 ? 0 : (shown <= 8 ? 1 : 2);
	const int rowH = tier == 0 ? 48 : (tier == 1 ? 38 : 28);
	*designW = (g_chapStatsSettings.layout == 2 || g_chapStatsSettings.layout == 4) ? 1240 : 940;
	*designH = 64 + 30 + count * rowH + (more > 0 ? 22 : 0) + 10;
	*maxWidthPct = 94;
}

// Build fonts at the quiet-band size while still in-game — loading Paint must not
// create fonts and must not blank the panel over a one-step scale mismatch.
static bool ChapStatsWarmFonts() {
	if (!MenuEnsureSurf()) return false;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 320 || sh < 240) return false;
	int designW = 940, designH = 280, maxWidthPct = 94;
	ChapStatsWarmDesign(&designW, &designH, &maxWidthPct);
	return ChapStatsEnsureFonts(ChapStatsQuietScale(sw, sh, designW, designH, maxWidthPct), true);
}

// BOT rows have no Steam friendsID. TAB / teammate HUD bind vgui/s_panel_* in
// live in-game Paint; the settle snapshot is quiet and must not CreateNewTextureID
// during the loading image. Bind the 8 survivor portraits while still in-game
// and keep the ISurface ids for quiet draw.
static int g_csFaceTex[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
static int g_csFaceEpoch = -1;

void ChapStatsPrefetchFaces() {
	if (!g_engine || !EngInGame() || EngDrawingLoading() || !g_surf) return;
	if (g_csFaceEpoch != SurfUiFontEpoch()) {
		for (int i = 0; i < 8; ++i) g_csFaceTex[i] = -1;
		g_csFaceEpoch = SurfUiFontEpoch();
	}
	for (int ch = 0; ch < 8; ++ch) {
		if (g_csFaceTex[ch] >= 0) continue;
		g_csFaceTex[ch] = TeamHudBindFace(ch, false);
	}
}

static int ChapStatsFaceTex(int ch) {
	if (ch < 0 || ch > 7) return -1;
	if (g_csFaceEpoch == SurfUiFontEpoch() && g_csFaceTex[ch] >= 0)
		return g_csFaceTex[ch];
	return -1;
}

// Steam if available; else s_panel face. No "?" letter in the avatar box —
// solid fill only when both miss. Never replaces an already-uploaded Steam tex.
int ChapStatsAvatarOrFace(uint32_t acct, int ch, bool quiet) {
	if (acct) {
		const int steam = TabAvatarTex(acct);
		if (steam >= 0) return steam;
	}
	if (ch < 0 || ch > 7) return -1;
	if (!quiet) {
		const int face = TeamHudBindFace(ch, false);
		if (face >= 0) {
			g_csFaceTex[ch] = face;
			g_csFaceEpoch = SurfUiFontEpoch();
			return face;
		}
	}
	return ChapStatsFaceTex(ch);
}

// Paint / Tick only: fonts + face binds. Never call from FireGameEvent.
void ChapStatsWarmAfterFreeze(int rawResolutionScale) {
	if (!ChapStatsSnapshot().valid) return;
	bool needFace = (g_csFaceEpoch != SurfUiFontEpoch());
	if (!needFace) {
		for (int i = 0; i < 8; ++i)
			if (g_csFaceTex[i] < 0) { needFace = true; break; }
	}
	const bool configChanged = g_csWarmSnapAt != ChapStatsSnapshot().frozenAt || g_csWarmLayout != g_chapStatsSettings.layout
		|| g_csWarmScale != g_chapStatsSettings.scale || g_csWarmRows != g_chapStatsSettings.maxRows
		|| g_csWarmRes != (g_chapStatsSettings.resScale ? 1 : 0)
		|| g_csWarmRawPct != rawResolutionScale || g_csWarmEpoch != SurfUiFontEpoch();
	const bool needFont = !g_csFonts.title || !g_csFonts.name || !g_csFonts.number || !g_csFonts.smallId
		|| g_csFontEpoch != SurfUiFontEpoch();
	if (!needFont && !configChanged && !needFace) return;
	const bool fontReady = (needFont || configChanged) ? ChapStatsWarmFonts() : true;
	if (needFace) ChapStatsPrefetchFaces();
	if (!fontReady) return;
	g_csWarmSnapAt = ChapStatsSnapshot().frozenAt;
	g_csWarmLayout = g_chapStatsSettings.layout;
	g_csWarmScale = g_chapStatsSettings.scale;
	g_csWarmRows = g_chapStatsSettings.maxRows;
	g_csWarmRes = g_chapStatsSettings.resScale ? 1 : 0;
	g_csWarmRawPct = rawResolutionScale;
	g_csWarmEpoch = SurfUiFontEpoch();
	int faces = 0;
	for (int i = 0; i < 8; ++i)
		if (g_csFaceTex[i] >= 0) ++faces;
	Log("chapstats: warm fonts=%d faces=%d",
		(g_csFonts.name && g_csFonts.number && g_csFonts.smallId) ? 1 : 0, faces);
}
