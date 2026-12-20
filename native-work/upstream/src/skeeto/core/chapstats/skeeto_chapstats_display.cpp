#include "chapstats/skeeto_chapstats_display.h"

#include "settings/skeeto_chapstats_settings.h"

// Manual page while settle/hold is up: -1 = follow auto rotation (shared with paint).
static int g_csPageManual = -1;
static bool g_csHeld = false;
static DWORD g_csHeldAt = 0;
static DWORD g_csRefreshAt = 0;
static DWORD g_csPageManualAt = 0;
static bool g_csPageKeyL = false, g_csPageKeyR = false;

DWORD ChapStatsPageMs() {
	int s = g_chapStatsSettings.pageSec;
	if (s < 3) s = 3;
	if (s > 8) s = 8;
	return (DWORD)s * 1000u;
}

void ChapStatsBeginHold() {
	if (!g_csHeld) g_csHeldAt = GetTickCount();
	g_csHeld = true;
	g_csRefreshAt = 0;
}

void ChapStatsEndHold() {
	g_csHeld = false;
}

bool ChapStatsHeld() {
	return g_csHeld;
}

DWORD ChapStatsHoldStartedAt() {
	return g_csHeldAt;
}

bool ChapStatsTakeRosterRefresh(DWORD now) {
	if (g_csRefreshAt && (LONG)(now - g_csRefreshAt) < 1000) return false;
	g_csRefreshAt = now;
	return true;
}

void ChapStatsResetPage() {
	g_csPageManual = -1;
	g_csPageManualAt = 0;
}

void ChapStatsDisplayReset() {
	ChapStatsEndHold();
	g_csRefreshAt = 0;
	ChapStatsResetPage();
}

bool ChapStatsManualPage() {
	return g_csPageManual >= 0;
}

int ChapStatsResolvePage(DWORD elapsed, int pages) {
	if (pages <= 0) return 0;
	const int autoPage = (int)((elapsed / ChapStatsPageMs()) % (DWORD)pages);
	const DWORD now = GetTickCount();
	auto edge = [](int vk, bool* prev) {
		const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
		const bool fire = down && !*prev;
		*prev = down;
		return fire;
	};
	int delta = 0;
	if (edge(VK_LEFT, &g_csPageKeyL)) delta = -1;
	if (edge(VK_RIGHT, &g_csPageKeyR)) delta = 1;
	if (delta) {
		int cur = g_csPageManual >= 0 ? g_csPageManual : autoPage;
		cur = (cur + delta + pages) % pages;
		g_csPageManual = cur;
		g_csPageManualAt = now;
	}
	if (g_csPageManual >= 0) {
		if (g_csPageManual >= pages) g_csPageManual = pages - 1;
		if ((LONG)(now - g_csPageManualAt) > 8000) {
			g_csPageManual = -1;
			return autoPage;
		}
		return g_csPageManual % pages;
	}
	return autoPage;
}
