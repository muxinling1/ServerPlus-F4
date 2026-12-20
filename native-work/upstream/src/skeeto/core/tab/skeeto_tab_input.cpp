#include "tab/skeeto_tab_input.h"
#include "tab/skeeto_tab_board.h"
#include "tab/skeeto_tab_board_state.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

#include <cstdio>

extern std::atomic_bool g_paintGameUiVisible;
bool HudCustomHidden();

static bool g_optTabBoard = false;
static int g_tabBoardDoubleMs = 280; // double-tap window; INI only (tab_board_double_ms=150..600)
static bool g_tabBoardShow = false; // Skeeto board currently held open (runtime only)

// Double-tap timing is per bind command; the two independent keybinds must not cross-trigger.
static DWORD g_tbLastDownAt[2] = {};
static bool g_tbHeld = false;
static DWORD g_tbHeldAt[2] = {};
static unsigned int g_tbHeldMask = 0;
static unsigned int g_tbVanillaMask = 0;
static unsigned int g_tbSkeetoMask = 0;
static bool g_tbVanillaOn = false;


bool TabBoardEnabled() { return g_optTabBoard; }
bool TabBoardShowing() { return g_optTabBoard && g_tabBoardShow; }
int TabBoardDoubleTapMs() { return g_tabBoardDoubleMs; }

void TabBoardResetInputDefaults() {
	g_optTabBoard = false;
	g_tabBoardDoubleMs = 280;
}

bool TabBoardLoadInputSetting(const char* line) {
	int v = 0;
	if (sscanf(line, "tab_board=%d", &v) == 1) { g_optTabBoard = v != 0; return true; }
	if (sscanf(line, "tab_board_double_ms=%d", &v) == 1) { g_tabBoardDoubleMs = v < 150 ? 150 : (v > 600 ? 600 : v); return true; }
	return false;
}

// ---- commands ----------------------------------------------------------------
// Board usable right now. Post-mission quiet still counts: the board draws
// then without material icons. GameUI on
// top (ESC menu, loading curtain) does not: the key falls back to +showscores.
static bool TabBoardActive() {
	return g_optTabBoard && !HudCustomHidden() && SkeetoFeaturesOn()
		&& g_engine && EngInGame() && !EngDrawingLoading()
		&& !g_paintGameUiVisible.load(std::memory_order_relaxed);
}

static void TabBoardSetVanilla(bool on) {
	if (on == g_tbVanillaOn) return;
	g_tbVanillaOn = on;
	EngClientCmdUnrestricted(on ? "+showscores" : "-showscores");
}

static void TabBoardApplyHeld() {
	g_tbHeld = g_tbHeldMask != 0;
	const bool skeeto = TabBoardActive() && ((g_tbSkeetoMask & g_tbHeldMask) != 0);
	g_tabBoardShow = skeeto;
	TabBoardSetVanilla(!skeeto && ((g_tbVanillaMask & g_tbHeldMask) != 0));
}

static void TabBoardDown(bool skeetoFirst, int source) {
	if (source < 1 || source > 2) return;
	const unsigned int bit = 1u << (source - 1);
	const int slot = source - 1;
	const DWORD now = GetTickCount();
	// Separate commands can both be present in a user's config; suppress repeats
	// per source so one held key cannot swallow the other source's press.
	if (g_tbHeldMask & bit) {
		if ((now - g_tbHeldAt[slot]) < 600u) {
			g_tbHeldAt[slot] = now;
			return;
		}
		g_tbHeldMask &= ~bit;
		g_tbVanillaMask &= ~bit;
		g_tbSkeetoMask &= ~bit;
	}
	if (!TabBoardActive()) {
		// Transparent fallback: behave exactly like a +showscores binding.
		g_tbLastDownAt[slot] = 0;
		g_tbHeldMask |= bit;
		g_tbVanillaMask |= bit;
		g_tbSkeetoMask &= ~bit;
		g_tbHeldAt[slot] = now;
		TabBoardApplyHeld();
		return;
	}
	const DWORD dblMs = (DWORD)(g_tabBoardDoubleMs < 150 ? 150 : (g_tabBoardDoubleMs > 600 ? 600 : g_tabBoardDoubleMs));
	const bool dbl = g_tbLastDownAt[slot] && (now - g_tbLastDownAt[slot]) <= dblMs;
	g_tbLastDownAt[slot] = dbl ? 0 : now;
	const bool skeeto = dbl ? !skeetoFirst : skeetoFirst;
	g_tbHeldMask |= bit;
	g_tbHeldAt[slot] = now;
	if (skeeto) {
		g_tbSkeetoMask |= bit;
		g_tbVanillaMask &= ~bit;
		TabBoardRequestGather();
	} else {
		g_tbVanillaMask |= bit;
		g_tbSkeetoMask &= ~bit;
	}
	TabBoardApplyHeld();
	// No Steam work on key-down: prefetch runs on Paint. Upload happens while drawn.
}

static void TabBoardUp(int source) {
	if (source < 1 || source > 2) return;
	const unsigned int bit = 1u << (source - 1);
	if (!(g_tbHeldMask & bit)) return;
	g_tbHeldMask &= ~bit;
	g_tbVanillaMask &= ~bit;
	g_tbSkeetoMask &= ~bit;
	TabBoardApplyHeld();
}

void SkCmd_TabDown(int*) { TabBoardDown(true, 1); }
void SkCmd_TabUp(int*) { TabBoardUp(1); }
void SkCmd_TabVanillaDown(int*) { TabBoardDown(false, 2); }
void SkCmd_TabVanillaUp(int*) { TabBoardUp(2); }

static void TabBoardClearHeld() {
	g_tbHeldMask = 0;
	g_tbVanillaMask = 0;
	g_tbSkeetoMask = 0;
	g_tbHeldAt[0] = g_tbHeldAt[1] = 0;
	g_tbLastDownAt[0] = g_tbLastDownAt[1] = 0;
	g_tbHeld = false;
	g_tabBoardShow = false;
	TabBoardSetVanilla(false);
}

void TabBoardToggle() {
	g_optTabBoard = !g_optTabBoard;
	g_tabBoardShow = false;
	TabBoardRequestGather();
	TabBoardClearCachedRows();
	if (!g_optTabBoard) {
		TabBoardClearHeld();
		TabBoardKillsClear();
	}
}

// Cheap per-paint guard: drop the Skeeto board when it can no longer be shown.
void TabBoardTick() {
	if (!g_tabBoardShow && !g_tbHeld && !g_tbVanillaOn) return;
	if (TabBoardActive()) return;
	g_tabBoardShow = false;
	TabBoardClearCachedRows();
	// Map change / disconnect: drop the held latch so a missed release can't stick.
	if (!g_engine || !EngInGame() || EngDrawingLoading()) {
		TabBoardClearHeld();
	}
}
