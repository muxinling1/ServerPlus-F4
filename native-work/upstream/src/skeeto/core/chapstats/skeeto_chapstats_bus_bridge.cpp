#include "chapstats/skeeto_chapstats_events_host.h"
#include "chapstats/skeeto_chapstats_lifecycle_host.h"
#include "chapstats/skeeto_chapstats_model.h"
#include "chapstats/skeeto_chapstats_panel_assets.h"
#include "chapstats/skeeto_chapstats_roster.h"
#include "chapstats/skeeto_chapstats_score_config.h"
#include "chapstats/skeeto_checkpoint_stats.h"
#include "clientux/system/skeeto_game_events_shared.h"
#include "clientux/system/skeeto_netvars.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"
#include "settings/skeeto_chapstats_settings.h"
#include "tab/skeeto_tab_avatar.h"
#include "tab/skeeto_tab_board.h"
#include "tab/skeeto_tab_input.h"
#include "ui_main/skeeto_mainui_battle_capture.h"
#include "ui_main/skeeto_mainui_services.h"
#include "view/skeeto_xhair_runtime_state.h"
#include "clientux/combat/skeeto_damage_events_queue.h"

extern int g_hudResolutionScaleRawPct;

bool ChapStatsSpecialTrackWanted() {
	return g_chapStatsSettings.enabled && g_chapStatsSettings.special;
}

bool ChapStatsScoreHudCaptureWanted(int uid) {
	return g_chapStatsSettings.enabled && g_chapStatsSettings.score && g_chapStatsSettings.scoreHud
		&& !HudCustomHidden() && uid > 0 && uid == g_localUserId;
}

bool ChapStatsCheckpointHasStat(int stat) {
	if (!CkptZombieKillsReady()) return false;
	switch (stat) {
	case kCsDeath: return g_offCkptDeaths >= 0;
	case kCsIncap: return g_offCkptIncaps >= 0;
	case kCsRevive: return g_offCkptReviveOther >= 0;
	}
	return false;
}

void ChapStatsCancelBattleCapture() {
	g_mainUiBattlePending = false;
}

void ChapStatsCapturePendingBattle(bool refreshPlayers) {
	if (!g_mainUiBattlePending) return;
	if (refreshPlayers) ChapStatsRefreshPlayers();
	MainUiHubCaptureLive(0);
	g_mainUiBattlePending = false;
}

void ChapStatsDrainPendingDamage() {
	if (DamageEventQueuePending()) DrainDamageEventQueue(true);
}

void ChapStatsWarmPanel() {
	ChapStatsWarmAfterFreeze(g_hudResolutionScaleRawPct);
}

bool ChapStatsGameUiVisible() {
	return g_paintGameUiVisible.load(std::memory_order_relaxed);
}

void ChapStatsAvatarPrefetch(bool customHud, bool stockHud) {
	const auto hudAccounts = customHud && TeamHudSteamAvatarsWanted() ? TeamHudSteamAvatarAccounts : nullptr;
	if (!TabAvatarPrefetch(customHud && (TabBoardEnabled() || g_chapStatsSettings.enabled),
		TabAvatarBoardAccounts, hudAccounts, stockHud)) return;
	if (customHud && g_chapStatsSettings.enabled) ChapStatsPrefetchFaces();
}

static ChapStatsScoreParts ChapStatsScoreOf(const ChapStatsRec& r) {
	return ChapStatsComputeScore(r, ChapStatsScoreWeights(),
		{ g_chapStatsSettings.kills, g_chapStatsSettings.specialInfected, g_chapStatsSettings.damage, g_chapStatsSettings.team, g_chapStatsSettings.special });
}

int ChapStatsScoreTotal(const ChapStatsRec& r) {
	return ChapStatsScoreOf(r).total;
}
