#include "chapstats/skeeto_chapstats_event_state.h"

#include "chapstats/skeeto_chapstats_model.h"

#include <cstring>

static constexpr int kCsScoreToastMax = 8;
static ChapStatsScoreToast g_csScoreToast[kCsScoreToastMax]{};
static int g_csScoreToastN = 0;
static ChapStatsCommonKillUndo g_csCiUndo{};
static int g_csTankDupUid[4] = {};
static uint32_t g_csTankDupAt[4] = {};
static int g_csTankDupNext = 0;

// AI Tank deaths may arrive as player_death(Tank) and tank_killed: credit once.
bool ChapStatsTankAlreadyCounted(int tankUid, uint32_t now) {
	for (int i = 0; i < 4; ++i)
		if (g_csTankDupUid[i] == tankUid && static_cast<int32_t>(now - g_csTankDupAt[i]) < 5000) return true;
	const int k = g_csTankDupNext & 3;
	g_csTankDupUid[k] = tankUid;
	g_csTankDupAt[k] = now;
	g_csTankDupNext = k + 1;
	return false;
}

void ChapStatsResetTankDedup(bool resetCursor) {
	memset(g_csTankDupUid, 0, sizeof(g_csTankDupUid));
	if (resetCursor) g_csTankDupNext = 0;
}

const ChapStatsCommonKillUndo& ChapStatsPendingCommonKill() {
	return g_csCiUndo;
}

void ChapStatsRememberCommonKill(const ChapStatsCommonKillUndo& undo) {
	g_csCiUndo = undo;
}

void ChapStatsForgetCommonKill() {
	g_csCiUndo = {};
}

void ChapStatsRevertCommonKill(ChapStatsRec& record, const ChapStatsCommonKillUndo& undo) {
	if (undo.undoCi && record.st[kCsCi] > 0) --record.st[kCsCi];
	if (undo.hs) {
		if (record.st[kCsHs] > 0) --record.st[kCsHs];
		if (record.hsKill[kCsCi] > 0) --record.hsKill[kCsCi];
	}
	if (undo.toast && g_csScoreToastN > 0) {
		const ChapStatsScoreToast& last = g_csScoreToast[g_csScoreToastN - 1];
		if (last.stat == kCsCi && last.born == undo.toastAt)
			--g_csScoreToastN;
	}
}

void ChapStatsClearScoreToasts() {
	g_csScoreToastN = 0;
}

void ChapStatsExpireScoreToasts(uint32_t now) {
	int w = 0;
	for (int i = 0; i < g_csScoreToastN; ++i)
		if ((now - g_csScoreToast[i].born) < kCsScoreToastLifeMs)
			g_csScoreToast[w++] = g_csScoreToast[i];
	g_csScoreToastN = w;
}

void ChapStatsAppendScoreToast(const ChapStatsScoreToast& toast) {
	ChapStatsExpireScoreToasts(toast.born);
	if (g_csScoreToastN == kCsScoreToastMax) {
		memmove(&g_csScoreToast[0], &g_csScoreToast[1], sizeof(g_csScoreToast[0]) * (kCsScoreToastMax - 1));
		g_csScoreToastN = kCsScoreToastMax - 1;
	}
	g_csScoreToast[g_csScoreToastN++] = toast;
}

int ChapStatsScoreToastCount() {
	return g_csScoreToastN;
}

const ChapStatsScoreToast& ChapStatsScoreToastFromNewest(int row) {
	return g_csScoreToast[g_csScoreToastN - 1 - row];
}
