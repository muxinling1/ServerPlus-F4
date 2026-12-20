#include "chapstats/skeeto_chapstats_native.h"
#include "bus/skeeto_host.h"
#include "platform/skeeto_vgui_panel.h"

#include <cstdio>
#include <cstring>

// Stock settle page has appeared this exit (transition_stats visible, or loading / !inGame).
// Door-close head stays unarmed; post-load quiet stays armed but we stop painting.
static bool g_csSettleArmed = false;
// Stock transition stats: bounded search state (park slot below).
static unsigned int g_csNatRoot = 0;      // transition_stats (search result, never touched)
static unsigned int g_csNatHit = 0;
static int g_csNatTries = 0;
static DWORD g_csNatSearchAt = 0;
static int g_csNatLog = 0;                // 0 idle, 1 hidden, 2 not found, 3 no child: log on change

// ---- stock transition stats ----------------------------------------------------
// Stock page = client viewport "transition_stats" (CTransitionStatsPanel). We only
// park its middle body SurvivorHighlightStatsPanel — keep the header (loading
// spinner / next map) and footer. Hiding the whole window blanks the load screen
// to pure black. Our panel draws in the band between header and tip bar; during
// IsDrawingLoadingImage that draw needs StartDrawing/FinishDrawing (see SurfDrawing*).
// Restore only when the snapshot ends — never force-show into a live chapter.
struct ChapStatsNatSlot {
	unsigned int pan;
	uint32_t identity;
	int x, y;
	bool saved, parked, wasVisible;
};
static ChapStatsNatSlot g_csNat{};

static bool ChapStatsIsTransitionRoot(const char* n, const char* cls) {
	return (n && n[0] && !_stricmp(n, "transition_stats"))
		|| (cls && cls[0] && !_stricmp(cls, "CTransitionStatsPanel"));
}

static bool ChapStatsIsHighlightBody(const char* n, const char* cls) {
	return (n && n[0] && !_stricmp(n, "SurvivorHighlightStatsPanel"))
		|| (cls && cls[0] && !_stricmp(cls, "CSurvivorHighlightStatsPanel"));
}

static void ChapStatsNatConsider(unsigned int p) {
	if (!p || g_csNatHit) return;
	if (ChapStatsIsTransitionRoot(HudVguiName(p), HudVguiClass(p)))
		g_csNatHit = p;
}

// VGUI work while connected between levels OR during the loading image: the
// highlight body paints under Fullscreen Root then too. Restore stays deferred
// until !loading so we never force-show into a live chapter.
static bool ChapStatsVguiCtxOk() {
	if (g_hvPanelFaulted || !HudVguiReady()) return false;
	if (!g_engine) return false;
	return EngConnected();
}

// Distinct roots, most likely first: client DLL, embedded surface, engine root, GameUI.
static int ChapStatsRoots(unsigned int* out) {
	const unsigned int cand[4] = {
		HudVguiEnginePanel(kPanelClientDll), HudVguiEmbedded(), HudVguiEnginePanel(0), HudVguiEnginePanel(1)
	};
	int n = 0;
	for (int i = 0; i < 4; ++i) {
		if (!cand[i]) continue;
		bool dup = false;
		for (int k = 0; k < n; ++k)
			if (out[k] == cand[i]) dup = true;
		if (!dup) out[n++] = cand[i];
	}
	return n;
}

// One line: up to 4 ancestors, i.e. which root the stock panel really hangs under.
static void ChapStatsLogChain(const char* tag, unsigned int p) {
	char buf[384];
	int len = 0;
	buf[0] = 0;
	unsigned int cur = HudVguiParent(p);
	for (int d = 0; d < 4 && cur && !g_hvPanelFaulted; ++d) {
		const int w = snprintf(buf + len, sizeof(buf) - (size_t)len, "%s%s/%s", d ? " < " : "",
			HudVguiName(cur), HudVguiClass(cur));
		if (w < 0) break;
		len += w;
		if (len >= (int)sizeof(buf) - 1) { len = (int)sizeof(buf) - 1; break; }
		const unsigned int up = HudVguiParent(cur);
		if (up == cur) break;
		cur = up;
	}
	Log("chapstats: %s pan=%u name=%s class=%s visible=%d parents=[%s]", tag, p,
		HudVguiName(p), HudVguiClass(p), HudVguiIsVisible(p) ? 1 : 0, buf);
}

static void ChapStatsNatSearch() {
	g_csNatHit = 0;
	unsigned int roots[4];
	const int nr = ChapStatsRoots(roots);
	unsigned int root = 0;
	for (int i = 0; i < nr && !root && !g_hvPanelFaulted; ++i) {
		g_csNatHit = 0;
		HudVguiVisitViewportLeaves(roots[i], ChapStatsNatConsider);
		if (g_csNatHit) root = g_csNatHit;
	}
	if (!root || g_hvPanelFaulted) { g_csNatHit = 0; return; }
	if (g_csNatRoot != root)
		ChapStatsLogChain("stock transition_stats found", root);
	g_csNatRoot = root;
	// Body only — never park the whole transition_stats window (that blanks load).
	unsigned int body = 0;
	unsigned int kids[64];
	const int nk = HudVguiFillKids(root, kids, 64);
	for (int i = 0; i < nk && !body && !g_hvPanelFaulted; ++i) {
		if (ChapStatsIsHighlightBody(HudVguiName(kids[i]), HudVguiClass(kids[i]))) {
			body = kids[i];
			break;
		}
		unsigned int g2[32];
		const int n2 = HudVguiFillKids(kids[i], g2, 32);
		for (int j = 0; j < n2 && !body && !g_hvPanelFaulted; ++j) {
			if (ChapStatsIsHighlightBody(HudVguiName(g2[j]), HudVguiClass(g2[j])))
				body = g2[j];
		}
	}
	if (!body || g_hvPanelFaulted) {
		g_csNatHit = 0;
		if (g_csNatLog != 3) {
			g_csNatLog = 3;
			Log("chapstats: no SurvivorHighlightStatsPanel child; vanilla left as is");
		}
		return;
	}
	const uint32_t id = HudVguiPanelIdentity(body);
	if (!id) { g_csNatHit = 0; return; }
	memset(&g_csNat, 0, sizeof(g_csNat));
	g_csNat.pan = body;
	g_csNat.identity = id;
	g_csNatHit = body;
}

static bool ChapStatsNatIdentityOk() {
	if (!g_csNat.pan) return false;
	const uint32_t id = HudVguiPanelIdentity(g_csNat.pan);
	return id && id == g_csNat.identity;
}

static void ChapStatsNatPark() {
	const unsigned int p = g_csNat.pan;
	if (!g_csNat.saved) {
		int x = 0, y = 0;
		HudVguiGetPos(p, &x, &y);
		if (g_hvPanelFaulted) return;
		if (x > -2000 && y > -2000) {
			g_csNat.x = x;
			g_csNat.y = y;
			g_csNat.wasVisible = HudVguiIsVisible(p);
			if (g_hvPanelFaulted) return;
			g_csNat.saved = true;
		}
	}
	int cx = 0, cy = 0;
	HudVguiGetPos(p, &cx, &cy);
	if (g_hvPanelFaulted) return;
	if (cx > -2000 || cy > -2000)
		HudVguiSetPos(p, -8000, -8000);
	if (g_hvPanelFaulted) return;
	// The parent cycles its highlight screens and may re-show the body: verify every
	// Paint, but only call SetVisible(false) when it is actually visible.
	if (HudVguiIsVisible(p)) {
		HudVguiSetVisible(p, false);
		if (g_hvPanelFaulted) return;
	}
	g_csNat.parked = true;
}

// Put the stats body back (position + the visibility it had when first parked) and
// forget every handle. Deferred while VGUI work is not allowed (loading image).
void ChapStatsNatRelease() {
	if (g_csNat.parked || g_csNat.saved) {
		if (g_hvPanelFaulted || !HudVguiReady() || (g_engine && EngDrawingLoading())) return;
		if (ChapStatsNatIdentityOk()) {
			if (g_csNat.saved) HudVguiSetPos(g_csNat.pan, g_csNat.x, g_csNat.y);
			if (!g_hvPanelFaulted && g_csNat.wasVisible) HudVguiSetVisible(g_csNat.pan, true);
			Log("chapstats: stock SurvivorHighlightStatsPanel restored%s", g_hvPanelFaulted ? " (fault)" : "");
		} else {
			Log("chapstats: stock SurvivorHighlightStatsPanel handle changed; dropped without touching it");
		}
	}
	memset(&g_csNat, 0, sizeof(g_csNat));
	g_csNatRoot = 0;
	g_csNatHit = 0;
	g_csNatTries = 0;
	g_csNatSearchAt = 0;
	g_csNatLog = 0;
}

// Before the original engine Paint (next to HudHideTick) so a re-shown stock body
// is parked again before it can draw. O(1) when off and idle.
void ChapStatsNativeTick(bool snapWant) {
	const bool loading = g_engine && EngDrawingLoading();
	const bool inGame = g_engine && EngInGame();
	// Keep searching / parking for the whole snapshot life. Timing alignment with
	// stock is done by g_csSettleArmed (only arm once transition_stats is visible
	// or the classic loading / !inGame window). Releasing on brief inGame&&!loading
	// flashes had left vanilla stats on subsequent chapter exits.
	if (!snapWant) {
		ChapStatsNativeReleaseIfTracked();
		ChapStatsNativeDisarm();
		return;
	}
	if (!ChapStatsVguiCtxOk()) return;
	if (g_hvPanelFaulted) return;
	if (!g_csNat.pan) {
		const DWORD now = GetTickCount();
		if (g_csNatSearchAt && (LONG)(now - g_csNatSearchAt) < 500) return;
		g_csNatSearchAt = now;
		++g_csNatTries;
		ChapStatsNatSearch();
		if (g_hvPanelFaulted) return;
		if (!g_csNat.pan) {
			// Loading / !inGame can still arm so we paint even if the body search lags.
			if (loading || !inGame) g_csSettleArmed = true;
			else if (g_csNatRoot && HudVguiIsVisible(g_csNatRoot) && !g_hvPanelFaulted)
				g_csSettleArmed = true;
			if (g_csNatTries >= 6 && g_csNatLog != 2) {
				g_csNatLog = 2;
				Log("chapstats: stock highlight body not found yet (%d tries, ingame=%d loading=%d); still looking",
					g_csNatTries, inGame ? 1 : 0, loading ? 1 : 0);
			}
			return;
		}
	}
	// Handle can change across a level load — drop and re-search next tick, never give up.
	if (!ChapStatsNatIdentityOk()) {
		if (g_hvPanelFaulted) return;
		Log("chapstats: stock SurvivorHighlightStatsPanel identity changed; re-search");
		memset(&g_csNat, 0, sizeof(g_csNat));
		g_csNatHit = 0;
		g_csNatRoot = 0;
		return;
	}
	const bool rootVis = g_csNatRoot && HudVguiIsVisible(g_csNatRoot);
	if (g_hvPanelFaulted) return;
	if (loading || !inGame || rootVis)
		g_csSettleArmed = true;
	if (!g_csSettleArmed) return; // door-close head: parent not up yet
	ChapStatsNatPark();
	if (g_csNat.parked && g_csNatLog != 1 && !g_hvPanelFaulted) {
		g_csNatLog = 1;
		Log("chapstats: stock SurvivorHighlightStatsPanel hidden (ingame=%d rootvis=%d)",
			inGame ? 1 : 0, rootVis ? 1 : 0);
	}
}


void ChapStatsNativeDisarm() {
	g_csSettleArmed = false;
}

void ChapStatsNativeRestartSearch() {
	g_csNatTries = 0;
	g_csNatSearchAt = 0;
}

void ChapStatsNativeReleaseIfTracked() {
	if (g_csNat.pan || g_csNatRoot || g_csNatTries)
		ChapStatsNatRelease();
}

bool ChapStatsNativeInSettlePhase(bool loading, bool inGame) {
	bool rootVis = false;
	if (g_csSettleArmed && g_csNatRoot && ChapStatsVguiCtxOk()) {
		rootVis = HudVguiIsVisible(g_csNatRoot);
		if (g_hvPanelFaulted) rootVis = false;
	}
	const bool stockUp = loading || !inGame || rootVis;
	return g_csSettleArmed && stockUp;
}
