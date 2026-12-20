#include "bus/commands/skeeto_skcmd_chap_bus_externs.h"
#include "chapstats/skeeto_chapstats_panel.h"
#include "chapstats/skeeto_chapstats_score_config.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include <cstdio>

void SkCmd_ChapStatsDown(int*) {
	if (!g_chapStatsSettings.enabled || !g_engine || !EngInGame()) return;
	ChapStatsBeginHold();
}
void SkCmd_ChapStatsUp(int*) {
	ChapStatsEndHold();
}
void SkCmd_ChapStatsScoreReload(int*) {
	if (ChapStatsScoreLoad())
		ConEcho("chapstats: score weights reloaded from skeeto_chapstats_score.ini");
	else
		ConEcho("chapstats: score reload failed (see log)");
}
