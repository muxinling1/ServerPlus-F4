#pragma once

#include "chapstats/skeeto_chapstats_model.h"
#include "tab/skeeto_panel_draw.h"

#include <cstddef>

struct ChapStatsPanelFonts {
	unsigned long title, name, number, smallId;
	int titlePx, namePx, smallPx;
};

struct ChapStatsPageOptions {
	bool score, overview;
	ChapStatsScoreCategories categories;
};

struct ChapStatsPanelView {
	const PanelStyle& style;
	const ChapStatsPanelFonts& fonts;
	const ChapStatsScoreW& weights;
	ChapStatsPageOptions pages;
	int layout, maxRows, scale, view;
	bool resScale;
	int localUserId;
	DWORD pageDuration;
	bool manualPage;
	bool (*ensureFonts)(int scale, bool allowCreate);
	void (*placeLine)(bool live, int humans, int bots, wchar_t* text, int capacity);
	int (*avatarOrFace)(uint32_t account, int character, bool quiet);
};

int ChapStatsPageCount(const ChapStatsPageOptions& options);
void ChapStatsFormatScore(wchar_t* out, size_t capacity, int cents, bool showPlus = false);
bool ChapStatsDrawPanel(const ChapStatsSet& records, const ChapStatsPanelView& panel,
	int selfUid, int page, DWORD elapsed, bool quiet, bool live, bool inGame, bool loading, int screenW, int screenH);
