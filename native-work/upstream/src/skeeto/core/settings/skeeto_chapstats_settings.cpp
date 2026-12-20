#include "bus/helpers/skeeto_surf_helpers.h"
#include "settings/skeeto_chapstats_settings.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>

ChapStatsSettings g_chapStatsSettings;

void ChapStatsResetSettings() {
	g_chapStatsSettings = {};
}

bool ChapStatsLoadSetting(const char* line) {
	int v;
	if (sscanf(line, "chapter_stats=%d", &v) == 1) { g_chapStatsSettings.enabled = v != 0; return true; }
	if (sscanf(line, "chapter_stats_rows=%d", &v) == 1) {
		g_chapStatsSettings.maxRows = v <= 4 ? 4 : (v <= 8 ? 8 : (v <= 12 ? 12 : 16));
		return true;
	}
	if (sscanf(line, "chapter_stats_scale=%d", &v) == 1) { g_chapStatsSettings.scale = HudClampScale(v); return true; }
	if (sscanf(line, "chapter_stats_res_scale=%d", &v) == 1) { g_chapStatsSettings.resScale = v != 0; return true; }
	if (sscanf(line, "chapter_stats_view=%d", &v) == 1) {
		g_chapStatsSettings.view = (v <= 0) ? 0 : (v >= 2 ? 2 : 1);
		return true;
	}
	if (sscanf(line, "chapter_stats_layout=%d", &v) == 1) {
		g_chapStatsSettings.layout = (v >= 0 && v <= 4) ? v : 1;
		return true;
	}
	if (sscanf(line, "chapter_stats_page_sec=%d", &v) == 1) {
		g_chapStatsSettings.pageSec = (v <= 3) ? 3 : (v <= 4 ? 4 : (v <= 5 ? 5 : (v <= 6 ? 6 : 8)));
		return true;
	}
	if (sscanf(line, "chapter_stats_score=%d", &v) == 1) { g_chapStatsSettings.score = v != 0; return true; }
	if (sscanf(line, "chapter_stats_page_overview=%d", &v) == 1) { g_chapStatsSettings.overview = v != 0; return true; }
	if (sscanf(line, "chapter_stats_page_kills=%d", &v) == 1) { g_chapStatsSettings.kills = v != 0; return true; }
	if (sscanf(line, "chapter_stats_page_dmg=%d", &v) == 1) { g_chapStatsSettings.damage = v != 0; return true; }
	if (sscanf(line, "chapter_stats_page_si=%d", &v) == 1) { g_chapStatsSettings.specialInfected = v != 0; return true; }
	if (sscanf(line, "chapter_stats_page_team=%d", &v) == 1) { g_chapStatsSettings.team = v != 0; return true; }
	if (sscanf(line, "chapter_stats_score_hud=%d", &v) == 1) { g_chapStatsSettings.scoreHud = v != 0; return true; }
	if (sscanf(line, "chapter_stats_score_hud_abs=%d", &v) == 1) { g_chapStatsSettings.scoreHudAbs = v != 0; return true; }
	if (sscanf(line, "chapter_stats_score_hud_offset_x=%d", &v) == 1) { g_chapStatsSettings.scoreHudOffX = v; return true; }
	if (sscanf(line, "chapter_stats_score_hud_offset_y=%d", &v) == 1) { g_chapStatsSettings.scoreHudOffY = v; return true; }
	if (sscanf(line, "chapter_stats_score_hud_scale=%d", &v) == 1) { g_chapStatsSettings.scoreHudScale = HudClampScale(v); return true; }
	if (sscanf(line, "chapter_stats_special=%d", &v) == 1) { g_chapStatsSettings.special = v != 0; return true; }
	if (sscanf(line, "chapter_stats_alpha=%d", &v) == 1) { g_chapStatsSettings.style.alpha = v < 60 ? 60 : (v > 100 ? 100 : v); return true; }
	if (PanelStyleLoadLine(line, "chapter_stats_style_", &g_chapStatsSettings.style)) return true;
	return false;
}

void ChapStatsSaveSettings(FILE* f) {
	fprintf(f, "chapter_stats=%d\nchapter_stats_rows=%d\nchapter_stats_scale=%d\nchapter_stats_res_scale=%d\nchapter_stats_view=%d\nchapter_stats_layout=%d\nchapter_stats_page_sec=%d\nchapter_stats_score=%d\nchapter_stats_score_hud=%d\nchapter_stats_special=%d\nchapter_stats_alpha=%d\n",
		g_chapStatsSettings.enabled ? 1 : 0, g_chapStatsSettings.maxRows, g_chapStatsSettings.scale, g_chapStatsSettings.resScale ? 1 : 0, g_chapStatsSettings.view, g_chapStatsSettings.layout,
		g_chapStatsSettings.pageSec, g_chapStatsSettings.score ? 1 : 0, g_chapStatsSettings.scoreHud ? 1 : 0,
		g_chapStatsSettings.special ? 1 : 0, g_chapStatsSettings.style.alpha);
	fprintf(f, "chapter_stats_page_overview=%d\nchapter_stats_page_kills=%d\nchapter_stats_page_dmg=%d\nchapter_stats_page_si=%d\nchapter_stats_page_team=%d\n",
		g_chapStatsSettings.overview ? 1 : 0, g_chapStatsSettings.kills ? 1 : 0, g_chapStatsSettings.damage ? 1 : 0,
		g_chapStatsSettings.specialInfected ? 1 : 0, g_chapStatsSettings.team ? 1 : 0);
	fprintf(f, "chapter_stats_score_hud_abs=%d\nchapter_stats_score_hud_offset_x=%d\nchapter_stats_score_hud_offset_y=%d\nchapter_stats_score_hud_scale=%d\n",
		g_chapStatsSettings.scoreHudAbs ? 1 : 0, g_chapStatsSettings.scoreHudOffX, g_chapStatsSettings.scoreHudOffY, g_chapStatsSettings.scoreHudScale);
	PanelStyleSave(f, "chapter_stats_style_", g_chapStatsSettings.style);
}

static void ChapStatsSettingsLoad(const char* key, const char* value) {
	if (!key || !key[0] || !value) return;
	if (strncmp(key, "chapter_stats", 13) != 0) return;
	char line[384];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	ChapStatsLoadSetting(line);
}

struct ChapStatsSettingsReg {
	ChapStatsSettingsReg() {
		SkeetoSettingsRegister({ "chap_stats", &ChapStatsSaveSettings, &ChapStatsSettingsLoad, &ChapStatsResetSettings });
	}
};
static ChapStatsSettingsReg g_chapStatsSettingsReg;
