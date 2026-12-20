#include "hud/satellite/skeeto_chapstats_score_hud.h"
#include "shared/skeeto_animation_clock.h"

#include "bus/helpers/skeeto_surf_helpers.h"
#include "chapstats/skeeto_chapstats_event_state.h"
#include "chapstats/skeeto_chapstats_events.h"
#include "chapstats/skeeto_chapstats_events_host.h"
#include "chapstats/skeeto_chapstats_panel.h"
#include "settings/skeeto_chapstats_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "killfeed/skeeto_killfeed_mod_externs.h"
#include "killfeed/skeeto_killfeed_types.h"
#include "menu/shell/skeeto_menu_pages.h"

#include <algorithm>
#include <cwchar>

// Score-change HUD has its own scale; keep its cache separate so opening it
// cannot make the chapter panel recreate fonts back and forth every frame.
static unsigned long g_csScoreFontNum = 0, g_csScoreFontSmall = 0;
static int g_csScorePxNum = 0, g_csScorePxSmall = 0, g_csScoreFontEpoch = -1;

static bool ChapStatsScoreHudEnsureFonts(int sc) {
	const int pxN = HudScalePxPanel(16, sc, g_chapStatsSettings.resScale);
	const int pxS = HudScalePxPanel(12, sc, g_chapStatsSettings.resScale);
	if (g_csScoreFontNum && g_csScoreFontSmall && g_csScoreFontEpoch == SurfUiFontEpoch()) {
		if (g_csScorePxNum == pxN && g_csScorePxSmall == pxS) return true;
	}
	const int fl = kFontFlagAntiAlias | kFontFlagDropShadow;
	static SurfOwnedHudFont scoreFont;
	g_csScoreFontNum = SurfAcquireOwnedHudFont(scoreFont, pxN, 800, fl);
	static SurfOwnedHudFont smallFont;
	g_csScoreFontSmall = SurfAcquireOwnedHudFont(smallFont, pxS, 700, fl);
	g_csScorePxNum = pxN;
	g_csScorePxSmall = pxS;
	g_csScoreFontEpoch = SurfUiFontEpoch();
	return g_csScoreFontNum && g_csScoreFontSmall;
}

static const wchar_t* ChapStatsScoreVictimName(int stat) {
	switch (stat) {
	case kCsSmoker: return UiText(UiId::TabBoardZcSmoker, L"舌头");
	case kCsBoomer: return UiText(UiId::TabBoardZcBoomer, L"胖子");
	case kCsHunter: return UiText(UiId::TabBoardZcHunter, L"猎人");
	case kCsSpitter: return UiText(UiId::TabBoardZcSpitter, L"口水");
	case kCsJockey: return UiText(UiId::TabBoardZcJockey, L"猴子");
	case kCsCharger: return UiText(UiId::TabBoardZcCharger, L"牛");
	case kCsTank: return UiText(UiId::ChapStatsColTank, L"坦克");
	case kCsWitch: return UiText(UiId::ChapStatsColWitch, L"女巫");
	default: return nullptr;
	}
}

static const wchar_t* ChapStatsScoreKillBonus(int detail) {
	switch (detail) {
	case kCsDetailMelee: return UiText(UiId::ChapStatsScoreBonusMelee, L"（近战）");
	case kCsDetailSkeet: return UiText(UiId::ChapStatsScoreBonusSkeet, L"（空爆）");
	case kCsDetailMeleeSkeet: return UiText(UiId::ChapStatsScoreBonusMeleeSkeet, L"（近战空爆）");
	case kCsDetailChargerLevel: return UiText(UiId::ChapStatsScoreBonusChargerLevel, L"（砍牛）");
	case kCsDetailCrownMelee: return UiText(UiId::ChapStatsScoreBonusCrownMelee, L"（近战杀妹）");
	default: return L"";
	}
}

static const wchar_t* ChapStatsScoreToastLabel(const ChapStatsScoreToast& toast, wchar_t* out, size_t cap) {
	if (toast.stat == kCsCi && toast.kind == kCsToastHeadshot)
		return UiText(UiId::ChapStatsScoreLabelCommonHeadshot, L"普感爆头击杀");
	if (toast.stat == kCsCi)
		return UiText(UiId::ChapStatsScoreLabelCommon, L"普通感染者击杀");
	if (toast.stat == kCsFfDamage)
		return UiText(UiId::ChapStatsScoreReasonFriendlyFire, L"黑枪伤害累计扣分");
	if (const wchar_t* victim = ChapStatsScoreVictimName(toast.stat)) {
		const bool headshot = toast.kind == kCsToastHeadshot;
		swprintf_s(out, cap,
			UiText(headshot ? UiId::ChapStatsScoreSiHeadshotFmt : UiId::ChapStatsScoreSiKillFmt,
				headshot ? L"爆头击杀%s" : L"击杀%s"), victim);
		wcsncat_s(out, cap, ChapStatsScoreKillBonus(toast.detail), _TRUNCATE);
		return out;
	}
	switch (toast.stat) {
	case kCsRevive: return UiText(UiId::ChapStatsScoreReasonRevive, L"扶起倒地队友");
	case kCsDefib: return UiText(UiId::ChapStatsScoreReasonDefib, L"电击复活队友");
	case kCsHeal: return UiText(UiId::ChapStatsScoreReasonHeal, L"治疗队友");
	case kCsRescue:
		switch (toast.detail) {
		case kCsDetailSmoker: return UiText(UiId::ChapStatsScoreRescueSmoker, L"解救被舌头控制的队友");
		case kCsDetailHunter: return UiText(UiId::ChapStatsScoreRescueHunter, L"解救被猎人扑倒的队友");
		case kCsDetailJockey: return UiText(UiId::ChapStatsScoreRescueJockey, L"解救被猴子骑乘的队友");
		case kCsDetailChargerPummel: return UiText(UiId::ChapStatsScoreRescueCharger, L"解救被牛控制的队友");
		default: return UiText(UiId::ChapStatsScoreReasonRescue, L"解救被控队友");
		}
	case kCsPinned:
		switch (toast.detail) {
		case kCsDetailSmoker: return UiText(UiId::ChapStatsScorePinnedSmoker, L"被舌头抓住");
		case kCsDetailHunter: return UiText(UiId::ChapStatsScorePinnedHunter, L"被猎人扑倒");
		case kCsDetailJockey: return UiText(UiId::ChapStatsScorePinnedJockey, L"被猴子骑乘");
		case kCsDetailChargerPummel: return UiText(UiId::ChapStatsScorePinnedChargerPummel, L"被牛殴打");
		default: return UiText(UiId::ChapStatsScoreReasonPinned, L"被特感控制");
		}
	case kCsIncap: return UiText(UiId::ChapStatsScoreReasonIncap, L"倒地");
	case kCsDeath: return UiText(UiId::ChapStatsScoreReasonDeath, L"死亡");
	case kCsTongueCut: return UiText(UiId::ChapStatsScoreReasonTongueCut, L"砍断舌头");
	case kCsMeleeSi: return UiText(UiId::ChapStatsScoreReasonMeleeSi, L"近战击杀特感");
	case kCsSkeet: return UiText(UiId::ChapStatsScoreReasonSkeet, L"空爆特感");
	case kCsMeleeSkeet: return UiText(UiId::ChapStatsScoreReasonMeleeSkeet, L"近战空爆特感");
	case kCsCrownMelee: return UiText(UiId::ChapStatsScoreReasonCrownMelee, L"近战杀妹");
	case kCsChargerLevel: return UiText(UiId::ChapStatsScoreReasonChargerLevel, L"砍牛");
	default: return UiText(UiId::ChapStatsScoreLabelSpecial, L"评分变化");
	}
}

static void ChapStatsScoreToastColor(int kind, int* r, int* g, int* b) {
	*r = 97; *g = 243; *b = 255;
	switch (kind) {
	case kCsToastSi: *r = 255; *g = 154; *b = 102; break;
	case kCsToastHeadshot: *r = 199; *g = 144; *b = 255; break;
	case kCsToastRevive: *r = 135; *g = 239; *b = 145; break;
	case kCsToastSupport: *r = 101; *g = 218; *b = 227; break;
	case kCsToastPenalty: *r = 255; *g = 97; *b = 114; break;
	case kCsToastSpecial: *r = 255; *g = 121; *b = 215; break;
	default: break;
	}
}

// Game/Paint thread only. Event path supplies bounded score deltas.
// Match kill-feed non-local rows: soft glass body, no opaque backdrop, no left color bar.
bool ChapStatsScoreHudNudgeScreen(int dx, int dy) {
	if (!dx && !dy) return false;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 320 || sh < 240) return false;
	const int sc = HudClampScale(g_chapStatsSettings.scoreHudScale);
	const auto U = [&](int v) { return HudScalePxPanel(v, sc, g_chapStatsSettings.resScale); };
	const int panelW = U(340);
	const int panelH = U(42) + 4 * (U(34) + U(5));
	const int minX = U(8), minY = U(8);
	const int maxX = (sw - U(8) - panelW > minX) ? sw - U(8) - panelW : minX;
	const int maxY = (sh - U(8) - panelH > minY) ? sh - U(8) - panelH : minY;
	if (!g_chapStatsSettings.scoreHudAbs) {
		g_chapStatsSettings.scoreHudOffX = sw * 70 / 100;
		g_chapStatsSettings.scoreHudOffY = sh * 31 / 100;
		g_chapStatsSettings.scoreHudAbs = true;
	}
	g_chapStatsSettings.scoreHudOffX = std::clamp(g_chapStatsSettings.scoreHudOffX + dx, minX, maxX);
	g_chapStatsSettings.scoreHudOffY = std::clamp(g_chapStatsSettings.scoreHudOffY + dy, minY, maxY);
	return true;
}

void ChapStatsScoreHudPaint() {
	const bool preview = HudMenuPage(kMenuPageChapStatsScoreHud);
	const bool active = g_chapStatsSettings.scoreHud && g_chapStatsSettings.enabled && g_chapStatsSettings.score;
	const bool peer = HudLayoutPeer(active, kMenuPageChapStatsScoreHud);
	if (!active) ChapStatsClearScoreToasts();
	if ((!active && !preview) || HudCustomHidden() || !g_run.load(std::memory_order_relaxed)
		|| !SkeetoFeaturesOn() || !g_engine || !EngInGame() || EngDrawingLoading()) {
		if (!preview) ChapStatsClearScoreToasts();
		return;
	}
	if (g_menuVisible && !g_menuParked && !preview && !peer) return;
	if (!MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 320 || sh < 240) return;
	const int sc = HudClampScale(g_chapStatsSettings.scoreHudScale);
	if (!ChapStatsScoreHudEnsureFonts(sc)) return;
	const auto U = [&](int v) { return HudScalePxPanel(v, sc, g_chapStatsSettings.resScale); };
	const int panelW = U(340), totalH = U(42), rowH = U(34), gap = U(5);
	const int stackH = totalH + 4 * (rowH + gap);
	int x = 0, y = 0;
	if (g_chapStatsSettings.scoreHudAbs) {
		HudPlaceAbs(sw, sh, panelW, stackH, g_chapStatsSettings.scoreHudOffX, g_chapStatsSettings.scoreHudOffY, &x, &y);
	} else {
		x = sw * 70 / 100;
		y = sh * 31 / 100;
	}
	const int minX = U(8), minY = U(8);
	const int maxX = (sw - U(8) - panelW > minX) ? sw - U(8) - panelW : minX;
	const int maxY = (sh - U(8) - stackH > minY) ? sh - U(8) - stackH : minY;
	x = std::clamp(x, minX, maxX);
	y = std::clamp(y, minY, maxY);
	const DWORD now = SkeetoAnimationMs();
	ChapStatsExpireScoreToasts(now);
	int total = 0;
	const ChapStatsSet& liveRecords = ChapStatsLiveRecords();
	const int n = (liveRecords.n >= 0 && liveRecords.n <= kCsRecMax) ? liveRecords.n : 0;
	for (int i = 0; i < n; ++i) {
		if (g_localUserId > 0 && liveRecords.rec[i].userid == g_localUserId) {
			total = ChapStatsScoreTotal(liveRecords.rec[i]);
			break;
		}
	}
	const int alpha = 230;
	const int totalY = y;
	KillFeedDrawGlass(x, totalY, panelW, totalH, alpha * 148 / 255);
	TbText(g_csScoreFontSmall, x + U(14), totalY + totalH / 2, g_csScorePxSmall,
		RGB(231, 235, 244), UiText(UiId::ChapStatsScoreTotal, L"本章总分"));
	wchar_t totalText[32]{};
	ChapStatsFormatScore(totalText, 32, total);
	TbTextRight(g_csScoreFontNum, x + panelW - U(14), totalY + totalH / 2, g_csScorePxNum,
		RGB(255, 207, 105), totalText);
	const int toastCount = ChapStatsScoreToastCount();
	const int show = toastCount < 4 ? toastCount : 4;
	for (int row = 0; row < show; ++row) {
		const ChapStatsScoreToast& toast = ChapStatsScoreToastFromNewest(row);
		const DWORD age = now - toast.born;
		int fade = 255;
		if (age < 140) fade = (int)(255u * age / 140u);
		else if (age > kCsScoreToastLifeMs - 400)
			fade = (int)(255u * (kCsScoreToastLifeMs - age) / 400u);
		if (fade < 8) continue;
		int cr = 0, cg = 0, cb = 0;
		ChapStatsScoreToastColor(toast.kind, &cr, &cg, &cb);
		if (toast.delta < 0) { cr = 255; cg = 97; cb = 114; }
		const int slide = age < 140 ? U(12) * (140 - (int)age) / 140 : 0;
		const int rx = x + slide;
		const int ry = totalY + totalH + gap + row * (rowH + gap);
		KillFeedDrawGlass(rx, ry, panelW, rowH, fade * 148 / 255);
		wchar_t label[64]{};
		TbText(g_csScoreFontSmall, rx + U(14), ry + rowH / 2, g_csScorePxSmall,
			RGB(235, 238, 246), ChapStatsScoreToastLabel(toast, label, 64));
		wchar_t deltaText[32]{};
		ChapStatsFormatScore(deltaText, 32, toast.delta, true);
		TbTextRight(g_csScoreFontNum, rx + panelW - U(14), ry + rowH / 2, g_csScorePxNum,
			RGB(cr, cg, cb), deltaText);
	}
}
