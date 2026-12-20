#include "chapstats/skeeto_chapstats_lifecycle.h"

#include "bus/helpers/skeeto_surf_helpers.h"
#include "chapstats/skeeto_chapstats_display.h"
#include "chapstats/skeeto_chapstats_event_state.h"
#include "chapstats/skeeto_chapstats_events_host.h"
#include "chapstats/skeeto_chapstats_lifecycle_host.h"
#include "chapstats/skeeto_chapstats_model.h"
#include "chapstats/skeeto_chapstats_native.h"
#include "chapstats/skeeto_chapstats_paint.h"
#include "chapstats/skeeto_chapstats_panel_assets.h"
#include "chapstats/skeeto_chapstats_score_config.h"
#include "chapstats/skeeto_chapstats_roster.h"
#include "settings/skeeto_chapstats_settings.h"
#include "hud/satellite/skeeto_hud.h"
#include "tab/skeeto_tab_avatar.h"

static void ChapStatsAvatarFlush() {
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	TabAvatarUploadTick(2);
}

static void ChapStatsClearAll() {
	ChapStatsCancelBattleCapture();
	ChapStatsClearScoreToasts();
	ChapStatsSetClear(ChapStatsLiveRecords());
	ChapStatsSnapshotReset();
	ChapStatsResetPanelWarmup();
	ChapStatsNativeDisarm();
	ChapStatsDisplayReset();
	ChapStatsResetTankDedup(true);
	ChapStatsNatRelease();
}

static void ChapStatsFreezeData(bool refreshPlayers) {
	ChapStatsSnapshotConsumeRequest();
	// Paint owns engine/entity reads. The round_start fallback can only freeze
	// the already cached player records before clearing the next round's state.
	if (refreshPlayers) ChapStatsRefreshPlayers();
	ChapStatsCapturePendingBattle(false);
	ChapStatsFreezeRecords();
	ChapStatsSnapshotMarkFrozen(GetTickCount());
	ChapStatsResetPanelWarmup();
	ChapStatsNativeDisarm();
	wchar_t campaign[64], chapter[64];
	MapHudCopyDisplayNames(g_elimLastMap, campaign, 64, chapter, 64);
	ChapStatsSnapshotSetLocation(g_elimLastMap, campaign, chapter);
	// Account for the next chapter immediately — do not wait for round_start.
	// Human userid is stable across maps; bots get new userids — both must wipe.
	ChapStatsSetClear(ChapStatsLiveRecords());
	ChapStatsClearScoreToasts();
	ChapStatsResetTankDedup(true);
	ChapStatsNativeRestartSearch();
	ChapStatsResetPage();
}

static void ChapStatsFreeze() {
	ChapStatsFreezeData(true);
	ChapStatsAvatarFlush();
	ChapStatsWarmPanel();
}

// Every Paint (before the in-game return). O(1) when off and idle.
void ChapStatsTick() {
	const ChapStatsSet& liveRecords = ChapStatsLiveRecords();
	if (!g_chapStatsSettings.enabled) {
		ChapStatsCancelBattleCapture();
		if (liveRecords.n || ChapStatsSnapshot().valid || ChapStatsHeld() || ChapStatsSnapshotPending())
			ChapStatsClearAll();
		return;
	}
	if (!g_engine || !EngConnected()) {
		ChapStatsCancelBattleCapture();
		if (liveRecords.n || ChapStatsSnapshot().valid || ChapStatsHeld() || ChapStatsSnapshotPending())
			ChapStatsClearAll();
		return;
	}
	// Drain copied PHC damage before the chapter snapshot freezes; no entity reads
	// happen on the event callback. A pending settle may resolve its final queue
	// while the old chapter is leaving the in-game state.
	if (ChapStatsSnapshotPending()) ChapStatsDrainPendingDamage();
	// Freeze ASAP (even mid-load / !inGame): map_transition may be followed by
	// loading before another in-game Paint, and round_start would wipe live data.
	if (ChapStatsSnapshotPending()) ChapStatsFreeze();
	// Finale / rescue escapes have no map_transition freeze. Event may already
	// have captured; Paint retries once if the roster was not ready yet.
	ChapStatsCapturePendingBattle(true);
	// Event-thread FreezeData leaves fonts/faces cold — warm while still in-game.
	if (ChapStatsSnapshot().valid && EngInGame() && !EngDrawingLoading())
		ChapStatsWarmPanel();
	if (!EngInGame() || EngDrawingLoading()) return;
	if (ChapStatsSnapshot().valid && !g_hudPostMissionQuiet
		&& ChapStatsSnapshotExpire(GetTickCount())) {
		ChapStatsNativeDisarm();
		ChapStatsSetClear(ChapStatsFrozenRecords());
		ChapStatsNativeReleaseIfTracked();
	}
}

void ChapStatsTransitionPaint(bool uiPanels, bool inGamePanels) {
	if (!g_chapStatsSettings.enabled) return;
	if (!uiPanels && !inGamePanels) return;
	if (!ChapStatsSnapshot().valid) return;
	const bool loading = g_engine && EngDrawingLoading();
	const bool inGame = g_engine && EngInGame();
	const bool gameUi = ChapStatsGameUiVisible();
	// Align with stock: paint only after settle is armed, and only while the stock
	// page would be up (loading / !inGame / transition_stats visible) — not the
	// door-close head or the post-load quiet tail.
	const bool nativePhase = ChapStatsNativeInSettlePhase(loading, inGame);
	const bool quietOk = ChapStatsQuietWanted() && nativePhase;
	if (quietOk && uiPanels && !(gameUi && inGame && !loading)
		&& g_chapStatsSettings.view != 2) {
		SurfDrawingLease drawing;
		if (drawing.ready) {
			const bool drew = ChapStatsPaint(true);
			if (drew) SurfFillFlush();
		}
	}
}

void ChapStatsFreezeFromEvent() {
	ChapStatsFreezeData(false);
}

void ChapStatsOnToggle() {
	ChapStatsClearAll();
	if (g_chapStatsSettings.enabled && g_chapStatsSettings.score) ChapStatsScoreLoad();
}
