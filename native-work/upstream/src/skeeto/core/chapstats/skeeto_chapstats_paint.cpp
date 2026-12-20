#include "chapstats/skeeto_chapstats_paint.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "chapstats/skeeto_chapstats_display.h"
#include "chapstats/skeeto_chapstats_model.h"
#include "chapstats/skeeto_chapstats_panel.h"
#include "chapstats/skeeto_chapstats_panel_assets.h"
#include "chapstats/skeeto_chapstats_score_config.h"
#include "chapstats/skeeto_chapstats_roster.h"
#include "settings/skeeto_chapstats_settings.h"
#include "hud/satellite/skeeto_hud.h"
#include "killfeed/skeeto_killfeed_mod_externs.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "tab/skeeto_tab_avatar.h"

#include <cwchar>

static ChapStatsPageOptions ChapStatsPageSettings() {
	return { g_chapStatsSettings.score, g_chapStatsSettings.overview,
		{ g_chapStatsSettings.kills, g_chapStatsSettings.specialInfected, g_chapStatsSettings.damage, g_chapStatsSettings.team, g_chapStatsSettings.special } };
}

bool ChapStatsQuietWanted() {
	return g_chapStatsSettings.enabled && ChapStatsSnapshot().valid && !HudCustomHidden()
		&& g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
}

bool ChapStatsLiveWanted() {
	return (g_chapStatsSettings.enabled && ChapStatsHeld())
		|| HudMenuPage(kMenuPageChapStats) || HudMenuPage(kMenuPageChapStatsStyle)
		|| HudMenuPage(kMenuPageChapStatsSize) || HudMenuPage(kMenuPageChapStatsDisplay);
}

// Vertical survivor cards. Same snapshot data as the table; layout only.
// Paint thread, only while the chapter panel is actually drawing.
static void ChapStatsPlaceLine(bool live, int humans, int bots, wchar_t* out, int outCap) {
	const auto& snapshot = ChapStatsSnapshot();
	wchar_t campaign[64]{}, level[64]{};
	if (live)
		MapHudCopyDisplayNames(g_elimLastMap, campaign, 64, level, 64);
	else {
		wcsncpy_s(campaign, snapshot.campaign, _TRUNCATE);
		wcsncpy_s(level, snapshot.chapter, _TRUNCATE);
		if (!campaign[0] && !level[0])
			MapHudCopyDisplayNames(snapshot.map, campaign, 64, level, 64);
	}
	char stem[64]{};
	MapHudStem(live ? g_elimLastMap : snapshot.map, stem, 64);
	int camp = 0, chap = 0;
	MapHudParse(stem, &camp, &chap);
	int total = 0;
	MapHudChapterCounts(stem, &chap, &total);
	wchar_t chapW[48]{};
	if (chap > 0 && total > 0)
		swprintf_s(chapW, UiText(UiId::TabBoardChapterOf, L"第 %d/%d 关"), chap, total);
	else if (chap > 0)
		swprintf_s(chapW, UiText(UiId::TabBoardChapter, L"第 %d 关"), chap);
	wchar_t who[64]{};
	swprintf_s(who, UiText(UiId::TabBoardHumansBots, L"真人 %d / BOT %d"), humans, bots);
	wchar_t code[64]{};
	const wchar_t* mapName = campaign;
	if (!mapName[0]) {
		if (level[0]) mapName = level;
		else {
			MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, stem, -1, code, 64);
			if (!code[0]) MultiByteToWideChar(CP_ACP, 0, stem, -1, code, 64);
			mapName = code;
		}
	}
	const bool showLevel = level[0] && mapName != level && wcscmp(level, mapName) != 0;
	// ASCII " / " only — Yahei via ISurface often lacks U+00B7 (·) and draws '?'.
	swprintf_s(out, outCap, L"%s%s%s%s%s%s%s",
		mapName,
		showLevel ? L" / " : L"",
		showLevel ? level : L"",
		chapW[0] ? L" / " : L"",
		chapW,
		(mapName[0] || chapW[0]) ? L" / " : L"",
		who);
}

bool ChapStatsPaint(bool quiet) {
	if (ChapStatsPageCount(ChapStatsPageSettings()) == 0) return false;
	const bool preview = HudMenuPage(kMenuPageChapStats) || HudMenuPage(kMenuPageChapStatsStyle)
		|| HudMenuPage(kMenuPageChapStatsSize) || HudMenuPage(kMenuPageChapStatsDisplay);
	const bool live = !quiet && (preview || ChapStatsHeld());
	if (!quiet && !live) return false;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return false;
	if (!g_engine || !MenuEnsureSurf()) return false;
	// The snapshot also draws while connected but not in game and while the engine
	// draws the loading image (level change): colored rects, text with the fonts
	// built before the load, and already uploaded avatar textures only.
	const bool loading = EngDrawingLoading();
	const bool inGame = EngInGame();
	if (live && (loading || !inGame)) return false;
	if (quiet && !inGame && !EngConnected()) return false;
	// [6] 过图显示 only gates the settle snapshot, not hold-key / menu preview.
	if (quiet && g_chapStatsSettings.view == 2) return false;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 320 || sh < 240) return false;
	const DWORD now = GetTickCount();
	if (live && ChapStatsTakeRosterRefresh(now)) {
		ChapStatsRefreshPlayers();
	}
	if (!quiet) TabAvatarUploadTick();
	const ChapStatsSet& S = live ? ChapStatsLiveRecords() : ChapStatsFrozenRecords();
	const DWORD base = live ? (preview ? 0u : ChapStatsHoldStartedAt()) : ChapStatsSnapshot().frozenAt;
	const DWORD elapsed = now - base;
	const int page = ChapStatsResolvePage(elapsed, ChapStatsPageCount(ChapStatsPageSettings()));

	int selfUid = 0;
	if (quiet && g_chapStatsSettings.view == 1) {
		const int local = EngLocal();
		PlayerInfo pi{};
		if (local > 0 && EngPlayerInfo(local, &pi)) selfUid = pi.userid;
	}

	const ChapStatsPanelView panel{
		g_chapStatsSettings.style, ChapStatsPanelFontCache(), ChapStatsScoreWeights(), ChapStatsPageSettings(),
		g_chapStatsSettings.layout, g_chapStatsSettings.maxRows, g_chapStatsSettings.scale, g_chapStatsSettings.view,
		g_chapStatsSettings.resScale, g_localUserId, ChapStatsPageMs(), ChapStatsManualPage(),
		ChapStatsEnsureFonts, ChapStatsPlaceLine, ChapStatsAvatarOrFace
	};
	return ChapStatsDrawPanel(S, panel, selfUid, page, elapsed, quiet, live, inGame, loading, sw, sh);
}
