#pragma once

#include "tab/skeeto_panel_draw.h"

inline constexpr PanelStyle kChapStatsStyleDefault = { 0, 91, 0, 0, 1, true, 12, 15, 21 }; // 91% = old alpha 232

struct ChapStatsSettings {
	bool enabled = false;
	int maxRows = 8;   // 4/8/12/16
	int scale = 100;
	bool resScale = true; // own res-adaptive (default on); never stacks with master
	// Transition settle view: 0=all, 1=self only, 2=hide ours + park stock middle (no numbers).
	int view = 0;
	// 0 = original table, 1 = original player cards, 2..4 = new chapter-board styles.
	int layout = 1;
	// Auto theme-page dwell (seconds). Manual ←→ still resumes auto after idle.
	int pageSec = 4; // 3/4/5/6/8
	// Scoring system; overview visibility is independent of scoring/toasts.
	bool score = true;
	bool overview = true;
	bool kills = true;
	bool damage = true; // Tank/Witch damage contribution page
	bool specialInfected = true;
	bool team = true;
	// Floating score changes + local total; requires both chapter stats and its score system.
	bool scoreHud = false;
	int scoreHudScale = 100;
	bool scoreHudAbs = false; // false preserves the legacy 70%/31% anchor until first move
	int scoreHudOffX = 0;
	int scoreHudOffY = 0;
	// Special-ops page + its score bonuses (default off; off = no page, no special score).
	bool special = false;
	PanelStyle style = kChapStatsStyleDefault;
};

extern ChapStatsSettings g_chapStatsSettings;

void ChapStatsResetSettings();
bool ChapStatsLoadSetting(const char* line);
void ChapStatsSaveSettings(FILE* f);
