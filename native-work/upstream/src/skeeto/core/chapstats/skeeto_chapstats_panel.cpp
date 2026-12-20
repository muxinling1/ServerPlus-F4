#include "chapstats/skeeto_chapstats_panel.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"

#include <cstdio>
#include <cwchar>

static constexpr int kCsPagesMax = 7;
static constexpr int kCsRateMinKills = 10; // headshot-rate "best" needs a real sample

// Score column ids for ChapStatsValue (not real st[] indices).
enum {
	kCsColSiSum = 100,
	kCsColHsRate = 101,
	kCsColScoreTotal = 200,
	kCsColScoreKills = 201,
	kCsColScoreHs = 202,
	kCsColScoreSupport = 203,
	kCsColScorePenalty = 204,
	kCsColScoreSpecial = 205,
	kCsColScoreDmg = 206
};

int ChapStatsPageCount(const ChapStatsPageOptions& options) {
	int n = 0;
	if (options.score && options.overview) ++n;
	if (options.categories.kills) ++n;
	if (options.categories.damage) ++n;
	if (options.categories.si) ++n;
	if (options.categories.team) ++n;
	if (options.categories.special) ++n;
	return n;
}

static int ChapStatsPageKind(const ChapStatsPageOptions& options, int slot) {
	int kinds[kCsPagesMax];
	int n = 0;
	if (options.score && options.overview) kinds[n++] = kCsKindScore;
	if (options.categories.kills) kinds[n++] = kCsKindKills;
	if (options.categories.damage) kinds[n++] = kCsKindDmg;
	if (options.categories.si) kinds[n++] = kCsKindSi;
	if (options.categories.team) kinds[n++] = kCsKindTeam;
	if (options.categories.special) kinds[n++] = kCsKindSpec;
	if (slot < 0 || slot >= n) return kCsKindKills;
	return kinds[slot];
}

static int ChapStatsFillTabLabels(const ChapStatsPageOptions& options, const wchar_t** out, int maxOut) {
	int n = 0;
	if (options.score && options.overview && n < maxOut)
		out[n++] = UiText(UiId::ChapStatsPageScore, L"评分总览");
	if (options.categories.kills && n < maxOut) out[n++] = UiText(UiId::ChapStatsPageKills, L"击杀与爆头");
	if (options.categories.damage && n < maxOut) out[n++] = UiText(UiId::ChapStatsPageDmg, L"Tank/Witch伤害贡献");
	if (options.categories.si && n < maxOut) out[n++] = UiText(UiId::ChapStatsPageSi, L"特感细分");
	if (options.categories.team && n < maxOut) out[n++] = UiText(UiId::ChapStatsPageTeam, L"团队贡献");
	if (options.categories.special && n < maxOut)
		out[n++] = UiText(UiId::ChapStatsPageSpec, L"特殊操作");
	return n;
}

static int ChapStatsHsKillSum(const ChapStatsRec& r) {
	int h = 0;
	for (int i = kCsCi; i <= kCsWitch; ++i) h += r.hsKill[i];
	if (r.st[kCsHs] > h) h = r.st[kCsHs];
	return h;
}

static int ChapStatsSiKills(const ChapStatsRec& r) {
	int k = 0;
	for (int i = kCsSmoker; i <= kCsCharger; ++i) k += r.st[i];
	return k;
}

static int ChapStatsPageScoreContribution(const ChapStatsPanelView& panel, const ChapStatsRec& r, int pageKind) {
	if (pageKind == kCsKindKills) {
		// This page shows all kills, including SI even when their detail tab is hidden.
		const ChapStatsScoreParts kills = ChapStatsComputeScore(r, panel.weights, {true, true, false, false, false});
		return kills.kills + kills.hs;
	}
	const ChapStatsScoreParts p = ChapStatsComputeScore(r, panel.weights, panel.pages.categories);
	switch (pageKind) {
	case kCsKindDmg:
		return p.dmg;
	case kCsKindSi:
		return p.siKills + p.siHs;
	case kCsKindTeam:
		return p.support + p.penalty;
	case kCsKindSpec:
		return p.special;
	case kCsKindScore:
	default:
		return p.total;
	}
}

static int ChapStatsDisplayScore(const ChapStatsPanelView& panel, const ChapStatsRec& r, int page) {
	if (!panel.pages.score) return ChapStatsKills(r);
	return ChapStatsPageScoreContribution(panel, r, ChapStatsPageKind(panel.pages, page));
}

static const wchar_t* ChapStatsDisplayScoreLabel(const ChapStatsPanelView& panel, int page) {
	if (!panel.pages.score)
		return UiText(UiId::ChapStatsCardKills, L"击杀");
	if (ChapStatsPageKind(panel.pages, page) == kCsKindScore)
		return UiText(UiId::ChapStatsCardScore, L"总分");
	return UiText(UiId::ChapStatsCardPageScore, L"本页得分");
}

static bool ChapStatsIsScoreCol(int col) {
	return col >= kCsColScoreTotal && col <= kCsColScoreDmg;
}

static bool ChapStatsIsPercentCol(int col) {
	return col == kCsColHsRate;
}

void ChapStatsFormatScore(wchar_t* out, size_t cap, int cents, bool showPlus) {
	const wchar_t* sign = cents < 0 ? L"-" : (showPlus && cents > 0 ? L"+" : L"");
	const long long magnitude = cents < 0 ? -(long long)cents : (long long)cents;
	const long long whole = magnitude / 100;
	const int fraction = (int)(magnitude % 100);
	if (!fraction) swprintf_s(out, cap, L"%s%lld", sign, whole);
	else if (fraction % 10 == 0) swprintf_s(out, cap, L"%s%lld.%d", sign, whole, fraction / 10);
	else swprintf_s(out, cap, L"%s%lld.%02d", sign, whole, fraction);
}

static void ChapStatsFormatValue(wchar_t* out, size_t cap, int value, int col) {
	if (value < 0 && !ChapStatsIsScoreCol(col)) wcscpy_s(out, cap, L"\x2014");
	else if (ChapStatsIsPercentCol(col)) swprintf_s(out, cap, L"%d%%", value);
	else if (ChapStatsIsScoreCol(col)) ChapStatsFormatScore(out, cap, value);
	else swprintf_s(out, cap, L"%d", value);
}

// Column value; -1 = not applicable ("—").
static int ChapStatsValue(const ChapStatsPanelView& panel, const ChapStatsRec& r, int col) {
	if (col == kCsColSiSum) return ChapStatsSiKills(r);
	if (col == kCsColHsRate) {
		// Include Witch in the denominator; numerator prefers event hsKill[] (reliable).
		const int k = ChapStatsKills(r) + r.st[kCsWitch];
		const int h = ChapStatsHsKillSum(r);
		return k > 0 ? (h * 100 + k / 2) / k : -1;
	}
	if (ChapStatsIsScoreCol(col)) {
		const ChapStatsScoreParts p = ChapStatsComputeScore(r, panel.weights, panel.pages.categories);
		switch (col) {
		case kCsColScoreTotal: return p.total;
		case kCsColScoreKills: return p.kills;
		case kCsColScoreHs: return p.hs;
		case kCsColScoreSupport: return p.support;
		case kCsColScorePenalty: return p.penalty;
		case kCsColScoreSpecial: return p.special;
		case kCsColScoreDmg: return p.dmg;
		default: break;
		}
	}
	return (col >= 0 && col < kCsStatN) ? r.st[col] : 0;
}

struct ChapStatsCol { int id; bool higher; UiId label; const wchar_t* zh; };

// ←/→ while the panel is on screen: step theme pages. After 8s idle, resume auto.
static bool ChapStatsPaintCards(const ChapStatsPanelView& panel, const ChapStatsSet& S, const int* idx, int shown, int more,
	int humans, int bots, const ChapStatsCol* cols, int nCols, const int* best, const bool* mark,
	int page, DWORD elapsed, bool quiet, bool live, bool inGame, bool loading, int sw, int sh) {
	const int nCards = shown > 0 ? shown : 1;
	// Three density bands: under 4, 4-8, and 9-16 players.
	const int kCardW = nCards < 4 ? 220 : (nCards <= 8 ? 180 : 118);
	const int kGap = 14;
	const int kCap = 52;
	// Extra height for the stronger label/value rows below the hero score.
	const int kCardH = nCols > 6 ? 508 : 480;
	const int designW = nCards * kCardW + (nCards > 1 ? (nCards - 1) * kGap : 0);
	const int designH = kCap + kCardH + (more > 0 ? 22 : 8);
	const int bandTop = quiet ? sh * 60 / 480 + sh / 60 : 0;
	const int bandBot = quiet ? sh * 415 / 480 - sh / 60 : sh;
	int sc = HudClampScale(panel.scale);
	{
		const int maxW = sw * 96 / 100;
		const int maxH = quiet ? (bandBot - bandTop) : sh * 92 / 100;
		const int wantW = HudScalePxPanel(designW, sc, panel.resScale);
		if (wantW > maxW && wantW > 0) sc = sc * maxW / wantW;
		const int wantH = HudScalePxPanel(designH, sc, panel.resScale);
		if (wantH > maxH && maxH > 0 && wantH > 0) sc = sc * maxH / wantH;
		const int fit = sc;
		sc = HudClampScale(sc);
		if (sc > fit && sc - kHudScaleStep >= kHudScaleMin) sc -= kHudScaleStep;
	}
	auto U = [&](int v) { return HudScalePxPanel(v, sc, panel.resScale); };
	if (!panel.ensureFonts(sc, inGame && !loading)) return false;

	const int W = U(designW), H = U(designH);
	const int x0 = (sw - W) / 2;
	int y0;
	if (quiet) {
		y0 = bandTop + (bandBot - bandTop - H) / 2;
		if (y0 < bandTop) y0 = bandTop;
	} else {
		y0 = (sh - H) * 2 / 5;
		if (y0 < U(8)) y0 = U(8);
	}
	PanelStyleColors ps{};
	PanelStyleResolve(panel.style, &ps);
	const int aSr = ps.accR, aSg = ps.accG, aSb = ps.accB;
	const int aBr = ps.hiR, aBg = ps.hiG, aBb = ps.hiB;
	const COLORREF cText = ps.text;
	const COLORREF cMuted = RGB(138, 148, 166);
	const COLORREF cDim = RGB(96, 104, 120);
	const COLORREF cBest = RGB(aBr, aBg, aBb);

	int tops[16]{};
	int topN = 0;
	const int lim = shown < 16 ? shown : 16;
	for (int i = 0; i < lim; ++i) {
		const ChapStatsRec& r = S.rec[idx[i]];
		int n = 0;
		for (int c = 0; c < nCols; ++c) {
			const int v = ChapStatsValue(panel, r, cols[c].id);
			const bool isBest = mark[c] && v == best[c]
				&& !(cols[c].id == kCsColHsRate && ChapStatsKills(r) < kCsRateMinKills);
			if (isBest) ++n;
		}
		tops[i] = n;
		if (n > topN) topN = n;
	}

	{
		const wchar_t* title = live ? UiText(UiId::ChapStatsTitleLive, L"本章累计（实时）")
			: UiText(UiId::ChapStatsTitle, L"章节结算");
		TbText(panel.fonts.title ? panel.fonts.title : panel.fonts.name, x0, y0 + U(16), panel.fonts.titlePx, cText, title);
		wchar_t sub[224]{};
		panel.placeLine(live, humans, bots, sub, 224);
		TbText(panel.fonts.smallId, x0, y0 + U(36), panel.fonts.smallPx, cMuted, sub);
		TbTextRight(panel.fonts.smallId, x0 + W, y0 + U(36), panel.fonts.smallPx, cDim,
			UiText(UiId::ChapStatsPageHint, L"← → 翻页"));

		const wchar_t* tabs[kCsPagesMax]{};
		const int pageN = ChapStatsFillTabLabels(panel.pages, tabs, kCsPagesMax);
		int xr = x0 + W;
		const int cy = y0 + U(16), bh = U(20), pad = U(8);
		for (int t = pageN - 1; t >= 0; --t) {
			const int w = SurfTextWFont(panel.fonts.smallId, tabs[t]) + pad * 2;
			xr -= w;
			if (t == page) {
				TbFillRound(xr, cy - bh / 2, xr + w, cy - bh / 2 + bh, bh / 2, aSr, aSg, aSb, 230);
				TbText(panel.fonts.smallId, xr + pad, cy, panel.fonts.smallPx, RGB(10, 24, 20), tabs[t]);
				if (!panel.manualPage) {
					const int pw = (int)((long long)w * (long long)(elapsed % panel.pageDuration) / (long long)panel.pageDuration);
					TbFill(xr, cy + bh / 2 + U(2), xr + pw, cy + bh / 2 + U(4), aSr, aSg, aSb, 220);
				} else {
					TbFill(xr, cy + bh / 2 + U(2), xr + w, cy + bh / 2 + U(4), aBr, aBg, aBb, 180);
				}
			} else {
				TbText(panel.fonts.smallId, xr + pad, cy, panel.fonts.smallPx, cMuted, tabs[t]);
			}
			xr -= U(10);
		}
	}

	const int cardsTop = y0 + U(kCap);
	const int step = U(kCardW + kGap);
	const int cardW = U(kCardW), cardH = U(kCardH);
	if (shown <= 0) {
		const int cx0 = x0, cy0 = cardsTop;
		PanelStyleDrawFrame(ps, cx0, cy0, cx0 + cardW, cy0 + cardH, U(10), cy0);
		TbTextCenter(panel.fonts.name, cx0 + cardW / 2, cy0 + cardH / 2, panel.fonts.namePx, cMuted,
			UiText(UiId::ChapStatsNoData, L"本章暂无统计数据"));
		return true;
	}
	for (int i = 0; i < shown && i < 16; ++i) {
		const ChapStatsRec& r = S.rec[idx[i]];
		const int cx0 = x0 + i * step;
		const int cx1 = cx0 + cardW;
		const int cy0 = cardsTop;
		const int cy1 = cy0 + cardH;
		const bool local = panel.localUserId > 0 && r.userid == panel.localUserId;
		const COLORREF tc = TeamHudCharColor(r.ch);
		const int cr = GetRValue(tc), cg = GetGValue(tc), cb = GetBValue(tc);
		PanelStyleDrawFrame(ps, cx0, cy0, cx1, cy1, U(12), cy0);
		TbFill(cx0 + U(12), cy0, cx1 - U(12), cy0 + U(4), local ? aBr : cr, local ? aBg : cg, local ? aBb : cb, 255);
		TbFill(cx0, cy0 + U(14), cx0 + U(4), cy1 - U(14), cr, cg, cb, 255);

		const int av = U(nCards <= 4 ? 84 : (nCards <= 6 ? 64 : 48));
		const int ax = cx0 + (cardW - av) / 2;
		const int ay = cy0 + U(16);
		TbFill(ax - U(3), ay - U(3), ax + av + U(3), ay + av + U(3), cr / 3 + 12, cg / 3 + 12, cb / 3 + 16, 255);
		TbFill(ax - 1, ay - 1, ax + av + 1, ay + av + 1, 255, 255, 255, 46);
		TbFill(ax, ay, ax + av, ay + av, 22, 24, 30, 255);
		const int tex = panel.avatarOrFace(r.acct, r.ch, quiet);
		if (tex >= 0) {
			SurfColor(255, 255, 255, 255);
			SurfDrawTextured(ax, ay, ax + av, ay + av, tex);
		}

		wchar_t name[48]{};
		wcsncpy(name, r.display[0] ? r.display : (r.name[0] ? r.name : L"?"), 47);
		name[47] = 0;
		const int nameMax = cardW - U(28);
		int len = (int)wcslen(name);
		while (len > 1 && SurfTextWFont(panel.fonts.name, name) > nameMax) {
			--len;
			name[len - 1] = L'.';
			name[len] = 0;
		}
		int ny = ay + av + U(16);
		TbTextCenter(panel.fonts.name, cx0 + cardW / 2, ny, panel.fonts.namePx,
			local ? RGB(255, 226, 168) : (r.bot ? RGB(186, 194, 208) : cText), name);
		if (r.bot) {
			const wchar_t* bot = L"BOT";
			const int bw = SurfTextWFont(panel.fonts.smallId, bot) + U(10);
			const int bx = cx0 + (cardW - bw) / 2;
			const int by = ny + U(14);
			TbFillRound(bx, by - U(8), bx + bw, by + U(8), U(4), 70, 76, 90, 230);
			TbTextCenter(panel.fonts.smallId, cx0 + cardW / 2, by, panel.fonts.smallPx, RGB(210, 216, 226), bot);
			ny = by + U(16);
		}

		wchar_t hero[16]{};
		const bool useScore = panel.pages.score;
		if (useScore) ChapStatsFormatScore(hero, 16, ChapStatsDisplayScore(panel, r, page));
		else swprintf_s(hero, 16, L"%d", ChapStatsKills(r));
		const int hy = ny + U(r.bot ? 18 : 28);
		const COLORREF heroC = local ? cBest : RGB(cr, cg, cb);
		TbTextCenter(panel.fonts.title ? panel.fonts.title : panel.fonts.number, cx0 + cardW / 2, hy, panel.fonts.titlePx, heroC, hero);
		TbTextCenter(panel.fonts.smallId, cx0 + cardW / 2, hy + U(16), panel.fonts.smallPx, cMuted,
			ChapStatsDisplayScoreLabel(panel, page));
		const int ruleY = hy + U(28);
		TbFill(cx0 + U(18), ruleY, cx1 - U(18), ruleY + 1, 255, 255, 255, 28);

		// Stat rows: brighter labels, same-band numbers, left rail so each pair
		// reads without competing with the hero score. Dense pages keep Small labels.
		const COLORREF cLabel = RGB(208, 216, 230);
		const bool dense = nCols > 6;
		const unsigned labelFont = dense ? panel.fonts.smallId : panel.fonts.name;
		const int labelPx = dense ? panel.fonts.smallPx : panel.fonts.namePx;
		const int rowH = U(dense ? 26 : 30);
		int sy = ruleY + U(14);
		for (int c = 0; c < nCols; ++c) {
			const int v = ChapStatsValue(panel, r, cols[c].id);
			wchar_t t[16]{};
			ChapStatsFormatValue(t, 16, v, cols[c].id);
			const bool isBest = mark[c] && v == best[c]
				&& !(cols[c].id == kCsColHsRate && ChapStatsKills(r) < kCsRateMinKills);
			const int ly = sy + c * rowH;
			const int rail = isBest ? 255 : (v > 0 ? 160 : 70);
			TbFill(cx0 + U(12), ly - U(7), cx0 + U(15), ly + U(7),
				isBest ? aBr : aSr, isBest ? aBg : aSg, isBest ? aBb : aSb, rail);
			TbText(labelFont, cx0 + U(20), ly, labelPx, isBest ? cBest : cLabel, UiText(cols[c].label, cols[c].zh));
			const int numW = SurfTextWFont(panel.fonts.number, t);
			if (isBest)
				TbFillRound(cx1 - U(14) - numW - U(8), ly - U(10), cx1 - U(10), ly + U(10), U(4), aBr, aBg, aBb, 48);
			TbTextRight(panel.fonts.number, cx1 - U(14), ly, panel.fonts.namePx, isBest ? cBest : (v > 0 ? cText : cDim), t);
		}
		if (topN > 0 && tops[i] == topN) {
			const wchar_t* rib = UiText(UiId::ChapStatsCardBest, L"本页最佳");
			const int rw = SurfTextWFont(panel.fonts.smallId, rib) + U(16);
			const int rx = cx0 + (cardW - rw) / 2;
			const int ry = cy1 - U(18);
			TbFillRound(rx, ry - U(9), rx + rw, ry + U(9), U(4), aBr, aBg, aBb, 210);
			TbTextCenter(panel.fonts.smallId, cx0 + cardW / 2, ry, panel.fonts.smallPx, RGB(28, 18, 8), rib);
		}
	}
	if (more > 0) {
		wchar_t t[48]{};
		swprintf_s(t, 48, UiText(UiId::TabBoardMore, L"还有 %d 人"), more);
		TbTextCenter(panel.fonts.smallId, x0 + W / 2, cardsTop + cardH + U(12), panel.fonts.smallPx, cDim, t);
	}
	return true;
}

// Four-column chapter board. It reuses the same snapshot, theme pages, cached
// faces and panel colors; only the selected layout reaches this painter.
static bool ChapStatsPaintCardGrid(const ChapStatsPanelView& panel, const ChapStatsSet& S, const int* idx, int shown, int more,
	int humans, int bots, const ChapStatsCol* cols, int nCols, const int* best, const bool* mark,
	int page, DWORD elapsed, bool quiet, bool live, bool inGame, bool loading, int sw, int sh) {
	const int count = shown > 0 ? shown : 1;
	const int gridCols = count < 4 ? count : 4;
	const int gridRows = (count + gridCols - 1) / gridCols;
	const int cardW = count < 4 ? 350 : (count <= 8 ? 320 : 294);
	const int gapX = 12, gapY = 10, headH = 72;
	const int cardH = gridRows >= 3 ? 162 : (gridRows == 2 ? 188 : 220);
	const int designW = gridCols * cardW + (gridCols - 1) * gapX + 24;
	const int designH = headH + gridRows * cardH + (gridRows - 1) * gapY + (more > 0 ? 24 : 12);
	const int bandTop = quiet ? sh * 60 / 480 + sh / 60 : 0;
	const int bandBot = quiet ? sh * 415 / 480 - sh / 60 : sh;
	int sc = HudClampScale(panel.scale);
	{
		const int maxW = sw * 94 / 100;
		const int maxH = quiet ? (bandBot - bandTop) : sh * 90 / 100;
		const int wantW = HudScalePxPanel(designW, sc, panel.resScale);
		if (wantW > maxW && wantW > 0) sc = sc * maxW / wantW;
		const int wantH = HudScalePxPanel(designH, sc, panel.resScale);
		if (wantH > maxH && maxH > 0 && wantH > 0) sc = sc * maxH / wantH;
		const int fit = sc;
		sc = HudClampScale(sc);
		if (sc > fit && sc - kHudScaleStep >= kHudScaleMin) sc -= kHudScaleStep;
	}
	auto U = [&](int v) { return HudScalePxPanel(v, sc, panel.resScale); };
	if (!panel.ensureFonts(sc, inGame && !loading)) return false;
	const int W = U(designW), H = U(designH);
	const int x0 = (sw - W) / 2;
	int y0 = quiet ? bandTop + (bandBot - bandTop - H) / 2 : (sh - H) * 2 / 5;
	if (y0 < (quiet ? bandTop : U(8))) y0 = quiet ? bandTop : U(8);
	const int x1 = x0 + W, y1 = y0 + H;
	PanelStyleColors ps{};
	PanelStyleResolve(panel.style, &ps);
	const COLORREF text = ps.text;
	const COLORREF muted = RGB(138, 148, 166);
	const COLORREF cLabel = RGB(208, 216, 230);
	const COLORREF cDim = RGB(96, 104, 120);
	const int ar = ps.accR, ag = ps.accG, ab = ps.accB;
	const int hr = ps.hiR, hg = ps.hiG, hb = ps.hiB;
	PanelStyleDrawFrame(ps, x0, y0, x1, y1, U(10), y0 + U(headH));
	TbFill(x0 + U(8), y0, x1 - U(8), y0 + U(3), ar, ag, ab, 255);
	const wchar_t* title = live ? UiText(UiId::ChapStatsTitleLive, L"本章累计（实时）")
		: UiText(UiId::ChapStatsTitle, L"章节结算");
	TbText(panel.fonts.title, x0 + U(18), y0 + U(25), panel.fonts.titlePx, text, title);
	wchar_t who[224]{};
	panel.placeLine(live, humans, bots, who, 224);
	TbText(panel.fonts.smallId, x0 + U(20), y0 + U(51), panel.fonts.smallPx, muted, who);
	const wchar_t* tabs[kCsPagesMax]{};
	const int pageN = ChapStatsFillTabLabels(panel.pages, tabs, kCsPagesMax);
	wchar_t pageLabel[96]{};
	if (pageN > 0 && page >= 0 && page < pageN)
		swprintf_s(pageLabel, 96, L"%s  %d / %d", tabs[page], page + 1, pageN);
	TbTextRight(panel.fonts.smallId, x1 - U(18), y0 + U(25), panel.fonts.smallPx, RGB(ar, ag, ab),
		pageLabel[0] ? pageLabel : UiText(UiId::ChapStatsPageHint, L"← → 翻页"));
	const int cardsX = x0 + U(12);
	const int cardsY = y0 + U(headH);
	const int cw = U(cardW), ch = U(cardH), gx = U(gapX), gy = U(gapY);
	if (shown <= 0) {
		TbTextCenter(panel.fonts.name, (x0 + x1) / 2, cardsY + ch / 2, panel.fonts.namePx, muted,
			UiText(UiId::ChapStatsNoData, L"本章暂无统计数据"));
		return true;
	}
	for (int i = 0; i < shown && i < 16; ++i) {
		const ChapStatsRec& r = S.rec[idx[i]];
		const int cx = cardsX + (i % gridCols) * (cw + gx);
		const int cy = cardsY + (i / gridCols) * (ch + gy);
		const int cx1 = cx + cw, cy1 = cy + ch;
		const bool local = panel.localUserId > 0 && r.userid == panel.localUserId;
		const COLORREF role = TeamHudCharColor(r.ch);
		PanelStyleDrawFrame(ps, cx, cy, cx1, cy1, U(8), cy);
		TbFill(cx + U(8), cy, cx1 - U(8), cy + U(3), local ? hr : ar, local ? hg : ag, local ? hb : ab, 255);
		const COLORREF rankColor = i == 0 ? RGB(hr, hg, hb) : (i < 3 ? RGB(ar, ag, ab) : muted);
		wchar_t rank[12]{};
		swprintf_s(rank, 12, L"%d", i + 1);
		TbText(panel.fonts.number, cx + U(12), cy + U(27), panel.fonts.namePx, rankColor, rank);
		const int av = U(gridRows >= 3 ? 34 : 42);
		const int ax = cx + U(42), ay = cy + U(10);
		TbFill(ax - 1, ay - 1, ax + av + 1, ay + av + 1, 255, 255, 255, 42);
		TbFill(ax, ay, ax + av, ay + av, 24, 28, 36, 255);
		const int tex = panel.avatarOrFace(r.acct, r.ch, quiet);
		if (tex >= 0) {
			SurfColor(255, 255, 255, 255);
			SurfDrawTextured(ax, ay, ax + av, ay + av, tex);
		}
		wchar_t name[48]{};
		wcsncpy(name, r.display[0] ? r.display : (r.name[0] ? r.name : L"?"), 47);
		name[47] = 0;
		const int nameX = ax + av + U(8);
		wchar_t score[24]{};
		if (panel.pages.score) ChapStatsFormatScore(score, 24, ChapStatsDisplayScore(panel, r, page));
		else swprintf_s(score, 24, L"%d", ChapStatsKills(r));
		const int scoreRight = cx1 - U(12);
		const wchar_t* scoreLabel = ChapStatsDisplayScoreLabel(panel, page);
		const int scoreLabelW = SurfTextWFont(panel.fonts.smallId, scoreLabel);
		const int scoreNumW = SurfTextWFont(panel.fonts.number, score);
		const int scoreLabelX = scoreRight - scoreNumW - U(6) - scoreLabelW;
		const int nameXMax = scoreLabelX - U(7);
		const int botW = r.bot ? U(38) : 0;
		const int nameMax = nameXMax - nameX - (botW ? botW + U(5) : 0);
		int nameLen = (int)wcslen(name);
		while (nameLen > 1 && SurfTextWFont(panel.fonts.name, name) > nameMax) {
			--nameLen; name[nameLen - 1] = L'.'; name[nameLen] = 0;
		}
		TbText(panel.fonts.name, nameX, cy + U(27), panel.fonts.namePx,
			local ? RGB(255, 226, 168) : (r.bot ? RGB(196, 205, 218) : text), name);
		if (r.bot) {
			const int bx = nameX + SurfTextWFont(panel.fonts.name, name) + U(5), by = cy + U(27), bw = U(38), bh = U(17);
			TbFillRound(bx, by - bh / 2, bx + bw, by + bh / 2, U(4), 70, 76, 90, 230);
			TbTextCenter(panel.fonts.smallId, bx + bw / 2, by, panel.fonts.smallPx, RGB(210, 216, 226), L"BOT");
		}
		TbText(panel.fonts.smallId, scoreLabelX, cy + U(27), panel.fonts.smallPx, muted, scoreLabel);
		TbTextRight(panel.fonts.number, scoreRight, cy + U(27), panel.fonts.namePx, RGB(255, 207, 105), score);
		TbFill(cx + U(10), cy + U(53), cx1 - U(10), cy + U(54), 255, 255, 255, 32);
		const int fields = nCols < 4 ? nCols : 4;
		const int statY = cy + U(61);
		const int fieldW = fields > 0 ? (cw - U(20)) / fields : cw - U(20);
		for (int c = 0; c < fields; ++c) {
			const int fx = cx + U(10) + c * fieldW;
			if (c > 0) TbFill(fx, statY + U(3), fx + 1, cy1 - U(8), 255, 255, 255, 24);
			const int v = ChapStatsValue(panel, r, cols[c].id);
			wchar_t value[20]{};
			ChapStatsFormatValue(value, 20, v, cols[c].id);
			const bool isBest = mark[c] && v == best[c]
				&& !(cols[c].id == kCsColHsRate && ChapStatsKills(r) < kCsRateMinKills);
			const COLORREF bestC = RGB(hr, hg, hb);
			TbFill(fx + fieldW / 2 - U(10), statY + U(2), fx + fieldW / 2 + U(10), statY + U(4),
				isBest ? hr : ar, isBest ? hg : ag, isBest ? hb : ab, isBest ? 255 : (v > 0 ? 150 : 70));
			TbTextCenter(panel.fonts.smallId, fx + fieldW / 2, statY + U(14), panel.fonts.smallPx,
				isBest ? bestC : cLabel, UiText(cols[c].label, cols[c].zh));
			TbTextCenter(panel.fonts.number, fx + fieldW / 2, statY + U(38), panel.fonts.namePx,
				isBest ? bestC : (v > 0 ? text : cDim), value);
		}
	}
	if (more > 0) {
		wchar_t t[48]{};
		swprintf_s(t, 48, UiText(UiId::TabBoardMore, L"还有 %d 人"), more);
		TbTextCenter(panel.fonts.smallId, (x0 + x1) / 2, y1 - U(6), panel.fonts.smallPx, muted, t);
	}
	return true;
}

// Tactical briefing: two wide player cards per row, with each active stat page
// shown as compact, comparable cells. This stays separate from the table and
// card-grid painters; only the selected layout performs these extra draws.
static bool ChapStatsPaintTactical(const ChapStatsPanelView& panel, const ChapStatsSet& S, const int* idx, int shown, int more,
	int humans, int bots, const ChapStatsCol* cols, int nCols, const int* best, const bool* mark,
	int page, DWORD elapsed, bool quiet, bool live, bool inGame, bool loading, int sw, int sh) {
	const int gridCols = shown <= 1 ? 1 : 2;
	const int gridRows = shown > 0 ? (shown + gridCols - 1) / gridCols : 1;
	const int cardH = shown > 8 ? 108 : (shown >= 4 ? 128 : 160);
	const int gapX = 12, gapY = 9, headH = 66, padX = 12;
	const int designW = 1240;
	const int designH = headH + gridRows * cardH + (gridRows - 1) * gapY + (more > 0 ? 22 : 10);
	const int bandTop = quiet ? sh * 60 / 480 + sh / 60 : 0;
	const int bandBot = quiet ? sh * 415 / 480 - sh / 60 : sh;
	int sc = HudClampScale(panel.scale);
	{
		const int maxW = sw * 94 / 100;
		const int maxH = quiet ? (bandBot - bandTop) : sh * 90 / 100;
		const int wantW = HudScalePxPanel(designW, sc, panel.resScale);
		if (wantW > maxW && wantW > 0) sc = sc * maxW / wantW;
		const int wantH = HudScalePxPanel(designH, sc, panel.resScale);
		if (wantH > maxH && wantH > 0) sc = sc * maxH / wantH;
		const int fit = sc;
		sc = HudClampScale(sc);
		if (sc > fit && sc - kHudScaleStep >= kHudScaleMin) sc -= kHudScaleStep;
	}
	auto U = [&](int v) { return HudScalePxPanel(v, sc, panel.resScale); };
	if (!panel.ensureFonts(sc, inGame && !loading)) return false;
	const int W = U(designW), H = U(designH);
	const int x0 = (sw - W) / 2;
	int y0;
	if (quiet) {
		y0 = bandTop + (bandBot - bandTop - H) / 2;
		if (y0 < bandTop) y0 = bandTop;
	} else {
		y0 = (sh - H) * 2 / 5;
		if (y0 < U(12)) y0 = U(12);
	}
	const int x1 = x0 + W;
	PanelStyleColors ps{};
	PanelStyleResolve(panel.style, &ps);
	const int aSr = ps.accR, aSg = ps.accG, aSb = ps.accB;
	const int aBr = ps.hiR, aBg = ps.hiG, aBb = ps.hiB;
	const COLORREF cText = ps.text;
	const COLORREF cMuted = RGB(138, 148, 166);
	const COLORREF cDim = RGB(96, 104, 120);
	const COLORREF cBest = RGB(aBr, aBg, aBb);
	PanelStyleDrawFrame(ps, x0, y0, x1, y0 + H, U(10), y0 + U(headH));
	TbFill(x0 + U(10), y0, x1 - U(10), y0 + U(3), aSr, aSg, aSb, 255);

	const wchar_t* title = live ? UiText(UiId::ChapStatsTitleLive, L"本章累计（实时）")
		: UiText(UiId::ChapStatsTitle, L"章节结算");
	TbText(panel.fonts.title ? panel.fonts.title : panel.fonts.name, x0 + U(20), y0 + U(23), panel.fonts.titlePx, cText, title);
	TbFillRound(x0 + U(242), y0 + U(12), x0 + U(366), y0 + U(34), U(9), aSr, aSg, aSb, 220);
	TbTextCenter(panel.fonts.smallId, x0 + U(304), y0 + U(23), panel.fonts.smallPx, RGB(10, 24, 20),
		UiText(UiId::ChapStatsLayoutTactical, L"战术简报"));
	wchar_t subtitle[224]{};
	panel.placeLine(live, humans, bots, subtitle, 224);
	TbText(panel.fonts.smallId, x0 + U(20), y0 + U(47), panel.fonts.smallPx, cMuted, subtitle);

	const wchar_t* tabs[kCsPagesMax]{};
	const int tabN = ChapStatsFillTabLabels(panel.pages, tabs, kCsPagesMax);
	int tabX = x1 - U(18);
	const int tabY = y0 + U(26), tabPad = U(7), tabH = U(21);
	for (int t = tabN - 1; t >= 0; --t) {
		const int tabW = SurfTextWFont(panel.fonts.smallId, tabs[t]) + tabPad * 2;
		tabX -= tabW;
		if (t == page) {
			TbFillRound(tabX, tabY - tabH / 2, tabX + tabW, tabY + tabH / 2, tabH / 2, aSr, aSg, aSb, 225);
			TbText(panel.fonts.smallId, tabX + tabPad, tabY, panel.fonts.smallPx, RGB(10, 24, 20), tabs[t]);
			if (!panel.manualPage) {
				const int progress = (int)((long long)tabW * (long long)(elapsed % panel.pageDuration) / (long long)panel.pageDuration);
				TbFill(tabX, tabY + tabH / 2 + U(2), tabX + progress, tabY + tabH / 2 + U(4), aSr, aSg, aSb, 200);
			} else {
				TbFill(tabX, tabY + tabH / 2 + U(2), tabX + tabW, tabY + tabH / 2 + U(4), aBr, aBg, aBb, 190);
			}
		} else {
			TbText(panel.fonts.smallId, tabX + tabPad, tabY, panel.fonts.smallPx, cMuted, tabs[t]);
		}
		tabX -= U(5);
	}

	const int bodyY = y0 + U(headH);
	const int bodyPad = U(padX), cardW = (W - bodyPad * 2 - U(gapX * (gridCols - 1))) / gridCols;
	if (shown <= 0) {
		const int cx = x0 + bodyPad, cy = bodyY;
		PanelStyleDrawFrame(ps, cx, cy, cx + cardW, cy + U(cardH), U(8), cy + U(30));
		TbTextCenter(panel.fonts.name, cx + cardW / 2, cy + U(cardH / 2), panel.fonts.namePx, cMuted,
			UiText(UiId::ChapStatsNoData, L"本章暂无统计数据"));
	}
	for (int i = 0; i < shown && i < 16; ++i) {
		const ChapStatsRec& r = S.rec[idx[i]];
		const int col = i % gridCols, row = i / gridCols;
		const int cx = x0 + bodyPad + col * (cardW + U(gapX));
		const int cy = bodyY + row * U(cardH + gapY), cy1 = cy + U(cardH);
		const bool local = panel.localUserId > 0 && r.userid == panel.localUserId;
		const COLORREF charColor = r.ch >= 0 ? TeamHudCharColor(r.ch) : RGB(101, 154, 177);
		PanelStyleDrawFrame(ps, cx, cy, cx + cardW, cy1, U(8), cy + U(30));
		if (local) TbFill(cx + U(2), cy + U(3), cx + U(5), cy1 - U(3), aBr, aBg, aBb, 255);
		else TbFill(cx + U(2), cy + U(3), cx + U(5), cy1 - U(3), GetRValue(charColor), GetGValue(charColor), GetBValue(charColor), 220);
		if (!local && ps.zebra && (i & 1))
			TbFill(cx + U(7), cy + U(3), cx + cardW - U(3), cy1 - U(3), ps.rowR, ps.rowG, ps.rowB, ps.bgA);

		wchar_t rank[16]{};
		swprintf_s(rank, 16, L"#%02d", i + 1);
		COLORREF rankColor = i == 0 ? cBest : i == 1 ? RGB(193, 202, 210) : i == 2 ? RGB(206, 151, 104) : cMuted;
		TbFillRound(cx + U(10), cy + U(7), cx + U(51), cy + U(27), U(6), GetRValue(rankColor) / 3,
			GetGValue(rankColor) / 3, GetBValue(rankColor) / 3, 230);
		TbTextCenter(panel.fonts.smallId, cx + U(30), cy + U(17), panel.fonts.smallPx, rankColor, rank);

		wchar_t name[48]{};
		wcsncpy(name, r.display[0] ? r.display : (r.name[0] ? r.name : L"?"), 47);
		name[47] = 0;
		const int av = U(22);
		const int ax = cx + U(58), ay = cy + U(5);
		TbFill(ax - 1, ay - 1, ax + av + 1, ay + av + 1, 255, 255, 255, 42);
		TbFill(ax, ay, ax + av, ay + av, 24, 28, 36, 255);
		const int tex = panel.avatarOrFace(r.acct, r.ch, quiet);
		if (tex >= 0) {
			SurfColor(255, 255, 255, 255);
			SurfDrawTextured(ax, ay, ax + av, ay + av, tex);
		}

		const int scoreW = U(154);
		const int botTagW = r.bot ? U(38) + U(5) : 0;
		const int nameMax = cardW - U(70) - scoreW - U(30) - botTagW;
		int nameLen = (int)wcslen(name);
		while (nameLen > 1 && SurfTextWFont(panel.fonts.name, name) > nameMax) {
			--nameLen;
			name[nameLen - 1] = L'.';
			name[nameLen] = 0;
		}
		TbText(panel.fonts.name, cx + U(86), cy + U(17), panel.fonts.namePx, cText, name);
		if (r.bot)
			TbText(panel.fonts.smallId, cx + U(90) + SurfTextWFont(panel.fonts.name, name), cy + U(17), panel.fonts.smallPx, cMuted, L"BOT");
		wchar_t score[32]{};
		if (panel.pages.score) ChapStatsFormatScore(score, 32, ChapStatsDisplayScore(panel, r, page));
		else swprintf_s(score, 32, L"%d", ChapStatsKills(r));
		const wchar_t* scoreLabel = ChapStatsDisplayScoreLabel(panel, page);
		const int scoreRight = cx + cardW - U(12);
		const int scoreNumW = SurfTextWFont(panel.fonts.number, score);
		const int scoreLabelW = SurfTextWFont(panel.fonts.smallId, scoreLabel);
		TbText(panel.fonts.smallId, scoreRight - scoreNumW - U(6) - scoreLabelW, cy + U(17),
			panel.fonts.smallPx, cMuted, scoreLabel);
		TbTextRight(panel.fonts.number, scoreRight, cy + U(17), panel.fonts.namePx, rankColor, score);

		const int metricRows = nCols > 0 ? (nCols + 3) / 4 : 1;
		const int actualCols = nCols < 4 ? nCols : 4;
		const COLORREF cLabel = RGB(208, 216, 230);
		const bool dense = shown > 8;
		const unsigned long valueFont = dense ? panel.fonts.smallId : panel.fonts.number;
		const int valueFontPx = dense ? panel.fonts.smallPx : panel.fonts.namePx;
		const int metricsTop = cy + U(34), metricsBottom = cy1 - U(5);
		const int cellGap = U(4), cellW = actualCols > 0
			? (cardW - U(20) - cellGap * (actualCols - 1)) / actualCols : cardW;
		const int cellH = (metricsBottom - metricsTop) / metricRows;
		for (int c = 0; c < nCols; ++c) {
			const int metricRow = c / 4, metricCol = c % 4;
			const int mx = cx + U(10) + metricCol * (cellW + cellGap);
			const int my = metricsTop + metricRow * cellH;
			const int value = ChapStatsValue(panel, r, cols[c].id);
			const bool isBest = mark[c] && value == best[c]
				&& !(cols[c].id == kCsColHsRate && ChapStatsKills(r) < kCsRateMinKills);
			TbFill(mx, my, mx + cellW, my + U(1), 255, 255, 255, 24);
			TbFill(mx + cellW / 2 - U(10), my + U(2), mx + cellW / 2 + U(10), my + U(4),
				isBest ? aBr : aSr, isBest ? aBg : aSg, isBest ? aBb : aSb, isBest ? 255 : (value > 0 ? 150 : 70));
			TbTextCenter(panel.fonts.smallId, mx + cellW / 2, my + U(10), panel.fonts.smallPx,
				isBest ? cBest : cLabel, UiText(cols[c].label, cols[c].zh));
			wchar_t valueText[24]{};
			ChapStatsFormatValue(valueText, 24, value, cols[c].id);
			TbTextCenter(valueFont, mx + cellW / 2, my + U(22), valueFontPx,
				isBest ? cBest : (value > 0 ? cText : cDim), valueText);
			if (cols[c].higher && value > 0 && best[c] > 0) {
				const int barX = mx + U(6), barW = cellW - U(12), barY = my + cellH - U(3);
				int fill = (int)((long long)barW * value / best[c]);
				if (fill > barW) fill = barW;
				TbFill(barX, barY, barX + barW, barY + U(2), 67, 76, 91, 165);
				if (fill > 0) TbFill(barX, barY, barX + fill, barY + U(2),
					isBest ? aBr : aSr, isBest ? aBg : aSg, isBest ? aBb : aSb, 225);
			}
		}
	}
	if (more > 0) {
		wchar_t t[64]{};
		swprintf_s(t, 64, UiText(UiId::ChapStatsMorePlayers, L"其余 %d 名玩家未显示"), more);
		TbTextCenter(panel.fonts.smallId, x0 + W / 2, y0 + H - U(5), panel.fonts.smallPx, cDim, t);
	}
	return true;
}

bool ChapStatsDrawPanel(const ChapStatsSet& S, const ChapStatsPanelView& panel,
	int selfUid, int page, DWORD elapsed, bool quiet, bool live, bool inGame, bool loading, int sw, int sh) {
	const int setN = (S.n >= 0 && S.n <= kCsRecMax) ? S.n : 0;
	// Rows: settle snapshot is already present-only. Live hold/preview keeps
	// absent humans that scored this chapter, but drops absent bots — idle
	// takeover leaves Louis/Francis BOT rows with leftover kills that look like
	// ghost bots next to the four humans still in the squad.
	int idx[kCsRecMax];
	int total = 0, humans = 0, bots = 0;
	for (int i = 0; i < setN; ++i) {
		const ChapStatsRec& r = S.rec[i];
		if (!r.survivor) continue;
		if (quiet) {
			if (!r.present) continue;
		} else if (!r.present) {
			if (r.bot || !ChapStatsRecAny(r)) continue;
		}
		if (panel.view == 1 && selfUid > 0 && r.userid != selfUid) continue;
		idx[total++] = i;
		if (r.bot) ++bots; else ++humans;
	}
	for (int i = 1; i < total; ++i) { // stable insertion sort: page score/kills, humans, userid
		const int key = idx[i];
		int j = i;
		while (j > 0) {
			const ChapStatsRec& a = S.rec[key];
			const ChapStatsRec& b = S.rec[idx[j - 1]];
			const int ka = ChapStatsDisplayScore(panel, a, page);
			const int kb = ChapStatsDisplayScore(panel, b, page);
			const bool before = ka != kb ? ka > kb : (a.bot != b.bot ? !a.bot : a.userid < b.userid);
			if (!before) break;
			idx[j] = idx[j - 1];
			--j;
		}
		idx[j] = key;
	}
	const int maxRows = panel.maxRows <= 4 ? 4 : (panel.maxRows <= 8 ? 8 : (panel.maxRows <= 12 ? 12 : 16));
	const int shown = total < maxRows ? total : maxRows;
	const int more = total - shown;

	// Accuracy / headshot-accuracy RecvProps resolve but stay 0 on the client for the
	// whole chapter (server does not push live values). Keep Skeeto-computed HS kill rate.
	static const ChapStatsCol kPage0[] = {
		{ kCsCi, true, UiId::ChapStatsColCi, L"普感" },
		{ kCsColSiSum, true, UiId::ChapStatsColSi, L"特感" },
		{ kCsTank, true, UiId::ChapStatsColTank, L"坦克" },
		{ kCsWitch, true, UiId::ChapStatsColWitch, L"女巫" },
		{ kCsHs, true, UiId::ChapStatsColHs, L"爆头" },
		{ kCsColHsRate, true, UiId::ChapStatsColHsRate, L"爆头击杀率" },
	};
	static const ChapStatsCol kPageDmg[] = {
		{ kCsTankDmg, true, UiId::ChapStatsColTankDmg, L"坦克伤害" },
		{ kCsWitchDmg, true, UiId::ChapStatsColWitchDmg, L"女巫伤害" },
	};
	static const ChapStatsCol kPage1[] = {
		{ kCsSmoker, true, UiId::TabBoardZcSmoker, L"舌头" },
		{ kCsBoomer, true, UiId::TabBoardZcBoomer, L"胖子" },
		{ kCsHunter, true, UiId::TabBoardZcHunter, L"猎人" },
		{ kCsSpitter, true, UiId::TabBoardZcSpitter, L"口水" },
		{ kCsJockey, true, UiId::TabBoardZcJockey, L"猴子" },
		{ kCsCharger, true, UiId::TabBoardZcCharger, L"牛" },
	};
	static const ChapStatsCol kPage2[] = {
		{ kCsPinned, false, UiId::ChapStatsColPinned, L"被控" },
		{ kCsIncap, false, UiId::ChapStatsColIncap, L"倒地" },
		{ kCsDeath, false, UiId::ChapStatsColDeath, L"死亡" },
		{ kCsRevive, true, UiId::ChapStatsColRevive, L"救起" },
		{ kCsDefib, true, UiId::ChapStatsColDefib, L"电击" },
		{ kCsHeal, true, UiId::ChapStatsColHeal, L"治疗队友" },
		{ kCsRescue, true, UiId::ChapStatsColRescue, L"解控" },
		{ kCsFfDamage, false, UiId::ChapStatsColFfDamage, L"黑枪" },
		{ kCsFfDamageTaken, false, UiId::ChapStatsColFfDamageTaken, L"被黑" },
	};
	static const ChapStatsCol kPageSpec[] = {
		{ kCsMeleeSi, true, UiId::ChapStatsColMeleeSi, L"近战特感" },
		{ kCsSkeet, true, UiId::ChapStatsColSkeet, L"空爆" },
		{ kCsMeleeSkeet, true, UiId::ChapStatsColMeleeSkeet, L"近战空爆" },
		{ kCsCrownMelee, true, UiId::ChapStatsColCrownMelee, L"近战杀妹" },
		{ kCsTongueCut, true, UiId::ChapStatsColTongueCut, L"砍舌" },
		{ kCsChargerLevel, true, UiId::ChapStatsColChargerLevel, L"砍牛" },
	};
	const int kind = ChapStatsPageKind(panel.pages, page);
	const ChapStatsCol* cols = kPage0;
	int nCols = 6;
	if (kind == kCsKindScore) {
		static ChapStatsCol scoreBuf[8];
		int sn = 0;
		scoreBuf[sn++] = { kCsColScoreKills, true, UiId::ChapStatsColScoreKills, L"击杀分" };
		scoreBuf[sn++] = { kCsColScoreHs, true, UiId::ChapStatsColScoreHs, L"爆头加分" };
		if (panel.pages.categories.damage) scoreBuf[sn++] = { kCsColScoreDmg, true, UiId::ChapStatsColScoreDmg, L"伤害分" };
		scoreBuf[sn++] = { kCsColScoreSupport, true, UiId::ChapStatsColScoreSupport, L"支援分" };
		scoreBuf[sn++] = { kCsColScorePenalty, true, UiId::ChapStatsColScorePenalty, L"惩罚" };
		if (panel.pages.categories.special) scoreBuf[sn++] = { kCsColScoreSpecial, true, UiId::ChapStatsColScoreSpecial, L"特殊加分" };
		if (panel.layout < 2) scoreBuf[sn++] = { kCsColScoreTotal, true, UiId::ChapStatsColScoreTotal, L"总分" };
		cols = scoreBuf;
		nCols = sn;
	} else if (kind == kCsKindDmg) {
		cols = kPageDmg;
		nCols = 2;
	} else if (kind == kCsKindSi) {
		cols = kPage1;
		nCols = 6;
	} else if (kind == kCsKindTeam) {
		cols = kPage2;
		nCols = 9;
	} else if (kind == kCsKindSpec) {
		cols = kPageSpec;
		nCols = 6;
	} else {
		cols = kPage0;
		nCols = 6;
	}

	// Best value per column over every listed row (hidden overflow rows included).
	int best[9];
	bool mark[9];
	for (int c = 0; c < nCols; ++c) {
		best[c] = -1;
		mark[c] = false;
		int lo = 0x7fffffff, hi = -0x7fffffff - 1, eligible = 0;
		for (int i = 0; i < total; ++i) {
			const ChapStatsRec& r = S.rec[idx[i]];
			if (cols[c].id == kCsColHsRate && ChapStatsKills(r) < kCsRateMinKills) continue;
			const int v = ChapStatsValue(panel, r, cols[c].id);
			if (v < 0 && !ChapStatsIsScoreCol(cols[c].id)) continue;
			++eligible;
			if (v < lo) lo = v;
			if (v > hi) hi = v;
		}
		if (eligible >= 2 && lo != hi) {
			best[c] = cols[c].higher ? hi : lo;
			mark[c] = true;
		}
	}

	if (panel.layout == 1)
		return ChapStatsPaintCards(panel, S, idx, shown, more, humans, bots, cols, nCols, best, mark,
			page, elapsed, quiet, live, inGame, loading, sw, sh);
	if (panel.layout == 3)
		return ChapStatsPaintCardGrid(panel, S, idx, shown, more, humans, bots, cols, nCols, best, mark,
			page, elapsed, quiet, live, inGame, loading, sw, sh);
	if (panel.layout == 2)
		return ChapStatsPaintTactical(panel, S, idx, shown, more, humans, bots, cols, nCols, best, mark,
			page, elapsed, quiet, live, inGame, loading, sw, sh);

	const int rowsD = shown > 0 ? shown : 1;
	const int tier = shown < 4 ? 0 : (shown <= 8 ? 1 : 2);
	const int rowD = tier == 2 ? 28 : (tier == 1 ? 38 : 48);
	const bool ranked = panel.layout == 4;
	const bool arcade = panel.layout == 4;
	const int kW = ranked ? 1240 : 940, kHead = 64, kColH = 34;
	const int designH = kHead + kColH + rowsD * rowD + (more > 0 ? 22 : 0) + 10;
	// Snapshot: keep clear of the stock transition header (res 0..60 of 480) and the
	// loading tip bar (res r65), in real pixels of this resolution.
	const int bandTop = quiet ? sh * 60 / 480 + sh / 60 : 0;
	const int bandBot = quiet ? sh * 415 / 480 - sh / 60 : sh;
	int sc = HudClampScale(panel.scale);
	{
		const int maxW = sw * 94 / 100;
		const int maxH = quiet ? (bandBot - bandTop) : sh * 90 / 100;
		const int wantW = HudScalePxPanel(kW, sc, panel.resScale);
		if (wantW > maxW && wantW > 0) sc = sc * maxW / wantW;
		const int wantH = HudScalePxPanel(designH, sc, panel.resScale);
		if (wantH > maxH && wantH > 0) sc = sc * maxH / wantH;
		const int fit = sc;
		sc = HudClampScale(sc);
		if (sc > fit && sc - kHudScaleStep >= kHudScaleMin) sc -= kHudScaleStep;
	}
	auto U = [&](int v) { return HudScalePxPanel(v, sc, panel.resScale); };
	if (!panel.ensureFonts(sc, inGame && !loading)) return false;

	const int W = U(kW), H = U(designH);
	const int x0 = (sw - W) / 2;
	int y0;
	if (quiet) {
		y0 = bandTop + (bandBot - bandTop - H) / 2;
		if (y0 < bandTop) y0 = bandTop;
	} else {
		y0 = (sh - H) * 2 / 5;
		if (y0 < U(12)) y0 = U(12);
	}
	const int x1 = x0 + W, y1 = y0 + H;
	PanelStyleColors ps{};
	PanelStyleResolve(panel.style, &ps);
	const int aSr = ps.accR, aSg = ps.accG, aSb = ps.accB; // accent (teal by default)
	const int aBr = ps.hiR, aBg = ps.hiG, aBb = ps.hiB;    // best / local (amber by default)
	const COLORREF cText = ps.text;
	const COLORREF cMuted = RGB(138, 148, 166);
	const COLORREF cLabel = RGB(208, 216, 230);
	const COLORREF cDim = RGB(96, 104, 120);
	const COLORREF cBest = RGB(aBr, aBg, aBb);

	const int headH = U(kHead);
	PanelStyleDrawFrame(ps, x0, y0, x1, y1, U(8), y0 + headH);
	TbFill(x0 + U(8), y0, x1 - U(8), y0 + U(3), aSr, aSg, aSb, 255);

	// Header: title + campaign / chapter line; theme tabs on the right.
	{
		const wchar_t* title = live ? UiText(UiId::ChapStatsTitleLive, L"本章累计（实时）")
			: UiText(UiId::ChapStatsTitle, L"章节结算");
		TbText(panel.fonts.title ? panel.fonts.title : panel.fonts.name, x0 + U(20), y0 + U(24), panel.fonts.titlePx, cText, title);
		wchar_t sub[224]{};
		panel.placeLine(live, humans, bots, sub, 224);
		TbText(panel.fonts.smallId, x0 + U(20), y0 + U(48), panel.fonts.smallPx, cMuted, sub);
		TbTextRight(panel.fonts.smallId, x1 - U(18), y0 + U(48), panel.fonts.smallPx, cDim,
			UiText(UiId::ChapStatsPageHint, L"← → 翻页"));

		const wchar_t* tabs[kCsPagesMax]{};
		const int pageN = ChapStatsFillTabLabels(panel.pages, tabs, kCsPagesMax);
		int xr = x1 - U(18);
		const int cy = y0 + U(24), bh = U(22), pad = U(9);
		for (int t = pageN - 1; t >= 0; --t) {
			const int w = SurfTextWFont(panel.fonts.smallId, tabs[t]) + pad * 2;
			xr -= w;
			if (t == page) {
				TbFillRound(xr, cy - bh / 2, xr + w, cy - bh / 2 + bh, bh / 3, aSr, aSg, aSb, 220);
				TbText(panel.fonts.smallId, xr + pad, cy, panel.fonts.smallPx, RGB(10, 24, 20), tabs[t]);
				if (!panel.manualPage) {
					const int pw = (int)((long long)w * (long long)(elapsed % panel.pageDuration) / (long long)panel.pageDuration);
					TbFill(xr, cy + bh / 2 + U(3), xr + pw, cy + bh / 2 + U(5), aSr, aSg, aSb, 200);
				} else {
					TbFill(xr, cy + bh / 2 + U(3), xr + w, cy + bh / 2 + U(5), aBr, aBg, aBb, 180);
				}
			} else {
				TbFillRound(xr, cy - bh / 2, xr + w, cy - bh / 2 + bh, bh / 3, 60, 66, 80, 200);
				TbText(panel.fonts.smallId, xr + pad, cy, panel.fonts.smallPx, RGB(200, 206, 216), tabs[t]);
			}
			xr -= U(6);
		}
	}

	const int xName = U(96), wName = U(240), xStats = U(360);
	const int scoreWidth = ranked ? U(112) : 0;
	const int barWidth = arcade ? U(210) : 0;
	const int barGap = arcade ? U(12) : 0;
	const int rightEdge = x1 - U(20);
	const int barX = arcade ? rightEdge - barWidth : 0;
	const int scoreRight = ranked ? rightEdge - barWidth - barGap : rightEdge;
	const int scoreX = ranked ? scoreRight - scoreWidth : rightEdge;
	const int dataRight = ranked ? scoreX - U(14) : rightEdge;
	int wStats = dataRight - (x0 + xStats);
	if (wStats < U(1)) wStats = U(1);
	const int colW = nCols > 0 ? wStats / nCols : wStats;
	auto colRight = [&](int c) { return x0 + xStats + colW * (c + 1) - U(10); };
	int barMetricMax = 0;
	if (arcade) {
		for (int i = 0; i < total; ++i) {
			const int value = ChapStatsDisplayScore(panel, S.rec[idx[i]], page);
			if (i == 0 || value > barMetricMax) barMetricMax = value;
		}
	}
	int y = y0 + headH;
	{
		const int cy = y + U(kColH) / 2 + U(1);
		if (ranked) {
			TbTextCenter(panel.fonts.smallId, x0 + U(31), cy, panel.fonts.smallPx, RGB(aSr, aSg, aSb), L"#");
		} else {
			TbFill(x0 + U(16), cy - U(7), x0 + U(19), cy + U(7), aSr, aSg, aSb, 255);
			TbText(panel.fonts.smallId, x0 + U(26), cy, panel.fonts.smallPx, RGB(aSr, aSg, aSb),
				UiText(UiId::TabBoardGroupSurv, L"生还者"));
		}
		TbText(panel.fonts.name, x0 + xName, cy, panel.fonts.namePx, cLabel, UiText(UiId::TabBoardColName, L"名字"));
		for (int c = 0; c < nCols; ++c)
			TbTextRight(panel.fonts.name, colRight(c), cy, panel.fonts.namePx, cLabel, UiText(cols[c].label, cols[c].zh));
		if (ranked) {
			const wchar_t* scoreLabel = ChapStatsDisplayScoreLabel(panel, page);
			TbTextRight(panel.fonts.name, scoreRight, cy, panel.fonts.namePx, RGB(aSr, aSg, aSb), scoreLabel);
		}
		TbFill(x0 + U(12), y + U(kColH) - 1, x1 - U(12), y + U(kColH), 255, 255, 255, 36);
		y += U(kColH);
	}
	const int rowH = U(rowD);
	const int avS = U(tier == 2 ? 20 : (tier == 1 ? 26 : 32));
	const int tagH = U(tier == 2 ? 16 : (tier == 1 ? 20 : 24));
	if (shown <= 0) {
		TbTextCenter(panel.fonts.name, (x0 + x1) / 2, y + rowH / 2, panel.fonts.namePx, cMuted,
			UiText(UiId::ChapStatsNoData, L"本章暂无统计数据"));
		y += rowH;
	}
	for (int i = 0; i < shown; ++i) {
		const ChapStatsRec& r = S.rec[idx[i]];
		const int ry0 = y, ry1 = y + rowH, cy = y + rowH / 2;
		const bool local = panel.localUserId > 0 && r.userid == panel.localUserId;
		if (local) {
			TbFill(x0 + U(8), ry0 + 1, x1 - U(8), ry1 - 1, aBr, aBg, aBb, 30);
			TbFill(x0 + U(8), ry0 + 1, x0 + U(11), ry1 - 1, aBr, aBg, aBb, 255);
		} else if (ps.zebra && (i & 1)) {
			TbFill(x0 + U(8), ry0 + 1, x1 - U(8), ry1 - 1, ps.rowR, ps.rowG, ps.rowB, ps.bgA);
		}
		if (ranked) {
			const int scoreBgRight = arcade ? barX - U(6) : x1 - U(10);
			TbFill(scoreX, ry0 + 1, scoreBgRight, ry1 - 1, aSr, aSg, aSb, local ? 40 : 24);
			wchar_t rankText[12]{};
			swprintf_s(rankText, 12, L"%d", i + 1);
			const COLORREF rc = i == 0 ? cBest : (i < 3 ? RGB(aSr, aSg, aSb) : cMuted);
			TbTextCenter(panel.fonts.number, x0 + U(31), cy, panel.fonts.namePx, rc, rankText);
		} else {
			const COLORREF tc = TeamHudCharColor(r.ch);
			TbFillRound(x0 + U(16), cy - tagH / 2, x0 + U(46), cy - tagH / 2 + tagH, U(5),
				GetRValue(tc), GetGValue(tc), GetBValue(tc), 235);
			TbTextCenter(panel.fonts.smallId, x0 + U(31), cy, panel.fonts.smallPx, RGB(255, 255, 255), TabCharTag(r.ch));
		}
		{
			const int ax = x0 + U(54), ay = cy - avS / 2;
			TbFill(ax - 1, ay - 1, ax + avS + 1, ay + avS + 1, 255, 255, 255, 40);
			TbFill(ax, ay, ax + avS, ay + avS, 30, 36, 46, 255);
			// Steam when Ready; else s_panel face (bots and pending humans). Never
			// draw "?" in the avatar box; never demote an uploaded Steam tex.
			const int tex = panel.avatarOrFace(r.acct, r.ch, quiet);
			if (tex >= 0) {
				SurfColor(255, 255, 255, 255);
				SurfDrawTextured(ax, ay, ax + avS, ay + avS, tex);
			}
		}
		{
			ChapStatsRec& rw = const_cast<ChapStatsRec&>(r);
			if (rw.fitPx != panel.fonts.namePx) {
				// Measured once per font size; the snapshot keeps its own copy.
				rw.fitPx = panel.fonts.namePx;
				wcsncpy(rw.fit, rw.display[0] ? rw.display : (rw.name[0] ? rw.name : L"?"), 47);
				rw.fit[47] = 0;
				const int maxW = wName - (r.bot ? U(40) : 0);
				int len = (int)wcslen(rw.fit);
				while (len > 1 && SurfTextWFont(panel.fonts.name, rw.fit) > maxW) {
					--len;
					rw.fit[len - 1] = L'.';
					rw.fit[len] = 0;
				}
			}
			const COLORREF nc = local ? RGB(255, 226, 168) : (r.bot ? RGB(186, 194, 208) : cText);
			TbText(panel.fonts.name, x0 + xName, cy, panel.fonts.namePx, r.present ? nc : cDim, r.fit);
			if (r.bot) {
				const int nw = SurfTextWFont(panel.fonts.name, r.fit);
				const int bx = x0 + xName + nw + U(6), bh = U(16), bp = U(5);
				const int bw = SurfTextWFont(panel.fonts.smallId, L"BOT") + bp * 2;
				TbFillRound(bx, cy - bh / 2, bx + bw, cy - bh / 2 + bh, bh / 3, 70, 76, 90, 230);
				TbText(panel.fonts.smallId, bx + bp, cy, panel.fonts.smallPx, RGB(210, 216, 226), L"BOT");
			}
		}
		for (int c = 0; c < nCols; ++c) {
			const int v = ChapStatsValue(panel, r, cols[c].id);
			wchar_t t[16]{};
			ChapStatsFormatValue(t, 16, v, cols[c].id);
			const bool isBest = mark[c] && v == best[c]
				&& !(cols[c].id == kCsColHsRate && ChapStatsKills(r) < kCsRateMinKills);
			const int xr = colRight(c);
			const int tw = SurfTextWFont(panel.fonts.number, t);
			if (isBest) {
				const int ph = U(tier == 2 ? 22 : 26), pp = U(8);
				TbFillRound(xr - tw - pp, cy - ph / 2, xr + pp, cy - ph / 2 + ph, ph / 3, aBr, aBg, aBb, 64);
			} else if (v > 0) {
				TbFill(xr - tw - U(4), cy + U(8), xr, cy + U(10), aSr, aSg, aSb, 90);
			}
			TbTextRight(panel.fonts.number, xr, cy, panel.fonts.namePx, isBest ? cBest : (v > 0 ? cText : cDim), t);
		}
		if (ranked) {
			const int metric = ChapStatsDisplayScore(panel, r, page);
			wchar_t metricText[24]{};
			if (panel.pages.score) ChapStatsFormatScore(metricText, 24, metric);
			else swprintf_s(metricText, 24, L"%d", metric);
			const COLORREF mc = local ? cBest : (i == 0 ? RGB(aSr, aSg, aSb) : (metric != 0 ? cText : cDim));
			TbTextRight(panel.fonts.number, scoreRight, cy, panel.fonts.namePx, mc, metricText);
			if (arcade) {
				const int bh = U(tier == 2 ? 11 : 14);
				const int by = cy - bh / 2;
				const int bw = barWidth;
				TbFillRound(barX, by, barX + bw, by + bh, bh / 2, 40, 49, 62, 220);
				int fill = 0;
				if (barMetricMax > 0 && metric > 0)
					fill = (int)((long long)bw * metric / barMetricMax);
				else if (metric == barMetricMax)
					fill = bw;
				if (fill < 0) fill = 0;
				if (fill > bw) fill = bw;
				if (fill > 0) {
					const COLORREF bc = i == 0 ? cBest : RGB(aSr, aSg, aSb);
					TbFillRound(barX, by, barX + fill, by + bh, bh / 2,
						GetRValue(bc), GetGValue(bc), GetBValue(bc), 235);
				}
			}
		}
		y += rowH;
	}
	if (more > 0) {
		wchar_t t[48]{};
		swprintf_s(t, 48, UiText(UiId::TabBoardMore, L"还有 %d 人"), more);
		TbText(panel.fonts.smallId, x0 + xName, y + U(11), panel.fonts.smallPx, cDim, t);
		y += U(22);
	}
	return true;
}
