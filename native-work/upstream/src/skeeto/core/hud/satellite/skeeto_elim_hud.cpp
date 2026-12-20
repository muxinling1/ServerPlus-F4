#include "settings/skeeto_hud_gate_settings.h"
#include "hud/satellite/skeeto_elim_hud.h"
#include "hud/satellite/skeeto_instrument_skin.h"
#include "hud/satellite/skeeto_elim_hud_externs.h"
#include "settings/skeeto_elim_hud_settings.h"
#include "hud/satellite/skeeto_elim_persist.h"
#include "chapstats/skeeto_checkpoint_stats.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_pages.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>

static int g_elimCkptZk[kCkptZkN]{};
static bool g_elimCkptHaveSample = false;

void ElimCkptResetSample() {
	g_elimCkptHaveSample = false;
}

// Paint: local m_checkpointZombieKills deltas drive elim CI/SI/Witch/Tank counts.
void ElimCkptPaintPump() {
	if ((!g_optElim && !SignalEnabled(SigKills)) || !CkptZombieKillsReady()) {
		g_elimCkptHaveSample = false;
		return;
	}
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
		|| !FeedbackLocalSurvivorActive() || !g_engine || !EngInGame()) {
		g_elimCkptHaveSample = false;
		return;
	}
	const int local = g_dbgLocalEnt.load(std::memory_order_relaxed);
	if (local <= 0) { g_elimCkptHaveSample = false; return; }
	void* me = EntGet(local);
	if (!EntReadable(me)) { g_elimCkptHaveSample = false; return; }
	int zk[kCkptZkN]{};
	if (!CkptReadZombieKills(me, zk)) return;
	if (!g_elimCkptHaveSample) {
		memcpy(g_elimCkptZk, zk, sizeof(zk));
		g_elimCkptHaveSample = true;
		return;
	}
	// A chapter/checkpoint reset invalidates the whole sample, not just one counter.
	for (int i = 0; i < kCkptZkN; ++i) {
		if (zk[i] < g_elimCkptZk[i]) {
			memcpy(g_elimCkptZk, zk, sizeof(zk));
			return;
		}
	}
	bool changed = false;
	for (int i = 0; i < kCkptZkN; ++i) {
		if (zk[i] == g_elimCkptZk[i]) continue;
		const int d = zk[i] - g_elimCkptZk[i];
		g_elimCkptZk[i] = zk[i];
		changed = true;
		if (i == 0) g_elimCi.fetch_add(d, std::memory_order_relaxed);
		else if (i >= 1 && i <= 6) g_elimSi.fetch_add(d, std::memory_order_relaxed);
		else if (i == 7) {
			g_elimWitch.fetch_add(d, std::memory_order_relaxed);
			g_elimSi.fetch_add(d, std::memory_order_relaxed);
		} else if (i == 8) g_elimTank.fetch_add(d, std::memory_order_relaxed);
	}
	if (changed) ElimPersistMarkChanged();
}

static SurfOwnedHudFont hudLayoutFontSlot;
static SurfOwnedHudFont hudLayoutSubFontSlot;
static SurfOwnedHudFont speedLayoutSubFontSlot;
static SurfOwnedHudFont timerLayoutSubFontSlot;
static SurfOwnedHudFont speedLayoutFontSlot;
static SurfOwnedHudFont timerLayoutFontSlot;

static DWORD g_roundT0 = 0;
static bool g_roundTiming = false;
static DWORD g_roundFrozenMs = 0;

static unsigned long g_speedFontId = 0;
static int g_speedFontTall = 0;
static unsigned long g_timerFontId = 0;
static int g_timerFontTall = 0;

void RoundTimerOnStart() {
	g_roundT0 = GetTickCount();
	g_roundTiming = true;
	g_roundFrozenMs = 0;
}

void RoundTimerOnEnd() {
	if (g_roundTiming) {
		g_roundFrozenMs = GetTickCount() - g_roundT0;
		g_roundTiming = false;
	}
}

DWORD RoundElapsedMs() {
	if (g_roundTiming) {
		DWORD now = GetTickCount();
		if (now >= g_roundT0) return now - g_roundT0;
		return 0;
	}
	return g_roundFrozenMs;
}

void ElimHudInvalidateSpeedTimerFonts() {
	g_speedFontId = 0;
	g_speedFontTall = 0;
	g_timerFontId = 0;
	g_timerFontTall = 0;
}

void SurfEnsureSpeedTimerFonts() {
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	const int speedWant = HudFontPx(g_speedFont);
	const int timerWant = HudFontPx(g_timerFont);
	if (!g_speedFontId || g_speedFontTall != speedWant) {
		static SurfOwnedHudFont speedFont;
		unsigned long f = SurfAcquireOwnedHudFont(speedFont, speedWant, 800, flags);
		if (f) {
			g_speedFontId = f;
			g_speedFontTall = speedWant;
		}
	}
	if (!g_timerFontId || g_timerFontTall != timerWant) {
		static SurfOwnedHudFont timerFont;
		unsigned long f = SurfAcquireOwnedHudFont(timerFont, timerWant, 800, flags);
		if (f) {
			g_timerFontId = f;
			g_timerFontTall = timerWant;
		}
	}
	SurfEnsureHudSubFont();
}

bool ElimLineOn(int i) {
	return i >= 0 && i < kElimLineCount && (g_elimShow & (1 << i)) != 0;
}

void ElimSetLine(int i, bool on) {
	if (i < 0 || i >= kElimLineCount) return;
	if (on)
		g_elimShow |= (1 << i);
	else
		g_elimShow &= ~(1 << i);
	g_elimShow &= kElimShowAll;
}

const wchar_t* ElimPresetName() {
	if (g_elimShow == kElimShowAll) return UiText(UiId::Text_3e616b8c, L"完整");
	if (g_elimShow == kElimShowCompact) return UiText(UiId::Text_2da3cd40, L"精简");
	return UiText(UiId::Text_c84b66c6, L"自定义");
}

static const wchar_t* ElimLabel(int which) {
	static const wchar_t* kEn[] = {
		L"Special Infected Kills",
		L"Common Infected Kills",
		L"SI Melee Kills",
		L"Skeet Kills",
		L"Melee Skeets",
		L"Headshot rate",
		L"Tank Kills",
		L"Witch Kills"
	};
	static const wchar_t* kZh[] = {
		L"特感击杀",
		L"普感击杀",
		L"特感刀杀",
		L"空爆数量",
		L"刀爆数量",
		L"爆头率",
		L"Tank 击杀",
		L"Witch 击杀"
	};
	if (which < 0 || which >= kElimLineCount) return L"";
	return UiHudLanguage(g_elimLang) ? kZh[which] : kEn[which];
}

int ElimCountAt(int which) {
	switch (which) {
	case 0: return g_elimSi.load(std::memory_order_relaxed);
	case 1: return g_elimCi.load(std::memory_order_relaxed);
	case 2: return g_elimSiMelee.load(std::memory_order_relaxed);
	case 3: return g_elimSkeet.load(std::memory_order_relaxed);
	case 4: return g_elimMeleeSkeet.load(std::memory_order_relaxed);
	case 6: return g_elimTank.load(std::memory_order_relaxed);
	case 7: return g_elimWitch.load(std::memory_order_relaxed);
	default: return 0;
	}
}

static void ElimFormatCount(int v, wchar_t* buf, int cap) {
	if (!buf || cap < 4) return;
	if (v < 0) v = 0;
	if (g_elimNumStyle == 1) {
		if (v < 10000) {
			swprintf_s(buf, cap, L"%d", v);
			return;
		}
		if (v < 100000000) {
			const double w = (double)v / 10000.0;
			if (w < 100.0) {
				swprintf_s(buf, cap, L"%.1f万", w);
				return;
			}
			if (w < 9999.5) {
				swprintf_s(buf, cap, L"%.0f万", w);
				return;
			}
		}
		swprintf_s(buf, cap, L"%.2f亿", (double)v / 100000000.0);
		return;
	}
	if (g_elimNumStyle == 2) {
		if (v < 1000) {
			swprintf_s(buf, cap, L"%d", v);
			return;
		}
		if (v < 1000000) {
			swprintf_s(buf, cap, L"%.1fK", (double)v / 1000.0);
			return;
		}
		const double m = (double)v / 1000000.0;
		if (m < 10.0)
			swprintf_s(buf, cap, L"%.2fM", m);
		else if (m < 100.0)
			swprintf_s(buf, cap, L"%.1fM", m);
		else
			swprintf_s(buf, cap, L"%.0fM", m);
		return;
	}
	swprintf_s(buf, cap, L"%d", v);
}

const wchar_t* ElimNumStyleName() {
	switch (g_elimNumStyle) {
	case 1: return UiText(UiId::Text_e4dadb6f, L"万/亿缩写");
	case 2: return UiText(UiId::Text_e61f7bba, L"K/M 缩写");
	default: return UiText(UiId::Text_25627ddc, L"完整数字");
	}
}

const wchar_t* ElimTankModeName() {
	return g_elimTankMode == 1 ? UiText(UiId::ElimTankModeAll, L"任意 Tank 死亡")
		: UiText(UiId::ElimTankModeOwn, L"仅自己击杀");
}

void ElimFormatLine(int which, wchar_t* buf, int cap) {
	if (!buf || cap < 8) return;
	if (which == 5) {
		const int tot = g_elimHsPool.load(std::memory_order_relaxed);
		const int hs = g_elimHs.load(std::memory_order_relaxed);
		if (tot <= 0)
			swprintf_s(buf, cap, L"%s: --", ElimLabel(5));
		else
			swprintf_s(buf, cap, L"%s: %d%%", ElimLabel(5), (hs * 100 + tot / 2) / tot);
		return;
	}
	wchar_t val[16]{};
	ElimFormatCount(ElimCountAt(which), val, 16);
	swprintf_s(buf, cap, L"%s: %s", ElimLabel(which), val);
}

static void ElimFormatValue(int which, wchar_t* buf, int cap) {
	if (!buf || cap < 4) return;
	if (which == 5) {
		const int tot = g_elimHsPool.load(std::memory_order_relaxed);
		const int hs = g_elimHs.load(std::memory_order_relaxed);
		if (tot <= 0) {
			swprintf_s(buf, cap, L"--");
			return;
		}
		swprintf_s(buf, cap, L"%d%%", (hs * 100 + tot / 2) / tot);
		return;
	}
	ElimFormatCount(ElimCountAt(which), buf, cap);
}

static COLORREF ElimLineColor(int which) {
	switch (which) {
	case 0: return RGB(255, 118, 88);
	case 1: return RGB(255, 214, 96);
	case 2: return RGB(186, 214, 255);
	case 3: return RGB(64, 220, 255);
	case 4: return RGB(130, 255, 168);
	case 6: return RGB(255, 96, 72);
	case 7: return RGB(214, 176, 255);
	default: return RGB(255, 186, 110);
	}
}

float LocalHorizSpeed() {
	if (!g_entlist || g_offAbsVelocity < 0 || g_offAbsVelocity > 0x4000) return 0.f;
	const int local = EngLocal();
	if (local <= 0) return 0.f;
	void* me = EntGet(local);
	if (!EntReadable(me)) return 0.f;
	float* pv = (float*)((uint8_t*)me + g_offAbsVelocity);
	if (!PtrCommitted(pv)) return 0.f;
	return sqrtf(pv[0] * pv[0] + pv[1] * pv[1]);
}

void ElimPaintHud() {
	const bool preview = HudMenuPage(5) || HudMenuPage(kMenuPageElimLines);
	if (!preview && !HudWantsDraw(g_optElim, 5)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame()) return;
	if (!MenuEnsureSurf()) return;
	SurfEnsureHudFont();
	SurfEnsureSpeedTimerFonts();
	if (!g_hudFont) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_elimScale;
	const int layoutPx = HudScalePx(g_elimLayoutFont, sc);
	const int layoutSubPx = HudScalePx(20, sc);
	unsigned long layoutFont = HudAcquireLayoutFont(layoutPx, hudLayoutFontSlot, 700);
	unsigned long layoutSub =
		HudAcquireLayoutFont(layoutSubPx, hudLayoutSubFontSlot, 650);
	if (!layoutFont) return;

	int ids[kElimLineCount]{};
	wchar_t vals[kElimLineCount][16]{};
	int nLines = 0;
	int labW = 0;
	int valW = 0;
	for (int i = 0; i < kElimLineCount; ++i) {
		if (!ElimLineOn(i)) continue;
		ids[nLines] = i;
		ElimFormatValue(i, vals[nLines], 16);
		const int lw = SurfTextWFont(layoutFont, ElimLabel(i));
		const int vw = SurfTextWFont(layoutFont, vals[nLines]);
		if (lw > labW) labW = lw;
		if (vw > valW) valW = vw;
		++nLines;
	}
	if (nLines <= 0 && !preview && !HudLayoutPeer(g_optElim, 5)) return;

	const wchar_t* title = UiHudLanguage(g_elimLang) ? L"击杀统计" : L"ELIMS";
	const wchar_t* tag = UiHudLanguage(g_elimLang) ? L"战斗" : L"COMBAT";
	const int titleW = SurfTextWFont(layoutFont, title);
	const int tagW = layoutSub ? SurfTextWFont(layoutSub, tag) : 0;
	const int lh = layoutPx + HudScalePx(3, sc);
	const int titleH = lh + HudScalePx(2, sc);
	const int gap = HudScalePx(14, sc);
	if (g_elimTexture) {
		using namespace instrument;
		const int rowH = layoutPx + HudScalePx(5, sc);
		const int textH = nLines > 0 ? nLines * rowH : layoutPx;
		const int textWidth = labW + HudScalePx(7, sc);
		Size size{HudScalePx(158, sc), HudScalePx(137, sc)};
		size = Fit(size, ElimTitle, titleW, layoutPx);
		size = Fit(size, ElimLabels, textWidth, textH);
		size = Fit(size, ElimValues, valW, textH);
		int px = 0, py = 0;
		if (DrawPlate(Elims, &g_elimAbs, &g_elimOffX, &g_elimOffY, g_elimAlign,
			sw, sh, size, &px, &py)) {
			SurfTextAt(layoutFont, px + Px(size.w, ElimTitle.left),
				CenterY(py, size, ElimTitle, layoutPx), RGB(252, 244, 231), title);
			int ty = py + Px(size.h, ElimLabels.top);
			const int leftX = px + Px(size.w, ElimLabels.left);
			const int valRight = px + Px(size.w, ElimValues.right);
			for (int i = 0; i < nLines; ++i, ty += rowH) {
				const COLORREF lc = ElimLineColor(ids[i]);
				SurfColor(GetRValue(lc), GetGValue(lc), GetBValue(lc), 220);
				SurfFill(leftX, ty + HudScalePx(3, sc), leftX + HudScalePx(2, sc), ty + layoutPx);
				SurfTextAt(layoutFont, leftX + HudScalePx(7, sc), ty, RGB(250, 244, 232), ElimLabel(ids[i]));
				SurfTextAt(layoutFont, valRight - SurfTextWFont(layoutFont, vals[i]), ty,
					RGB(31, 24, 20), vals[i]);
			}
			return;
		}
	}
	const int padX = HudScalePx(12, sc);
	const int padY = HudScalePx(10, sc);
	int inner = labW + gap + valW;
	if (titleW + tagW + HudScalePx(12, sc) > inner) inner = titleW + tagW + HudScalePx(12, sc);
	if (inner < HudScalePx(80, sc)) inner = HudScalePx(80, sc);
	const int panelW = padX * 2 + inner;
	const int panelH =
		padY * 2 + titleH + HudScalePx(6, sc) + (nLines > 0 ? nLines * lh : 0) + HudScalePx(4, sc);

	int x = 0, y = 0;
	HudFinalizePos(&g_elimAbs, &g_elimOffX, &g_elimOffY, g_elimAlign, sw, sh, panelW, panelH, &x, &y);

	const COLORREF accent = RGB(255, 118, 88);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudTopAccent(x, y, panelW, accent, 3);
	HudCornerBrackets(x, y, panelW, panelH, HudScalePx(10, sc), accent, preview ? 200 : 120);

	const int tx = x + padX;
	int ty = y + padY + HudScalePx(4, sc);
	SurfTextAt(g_hudFont, tx, ty, RGB(255, 236, 214), title);
	if (g_hudSubFont && tagW > 0)
		HudTagPill(x + panelW - padX - tagW - HudScalePx(8, sc), ty + 1, g_hudSubFont, tag,
			RGB(255, 220, 196), RGB(255, 118, 88));
	ty += titleH + HudScalePx(2, sc);
	SurfColor(255, 255, 255, 36);
	SurfFill(tx, ty, x + panelW - padX, ty + 1);
	ty += HudScalePx(4, sc);
	for (int i = 0; i < nLines; ++i) {
		const COLORREF lc = ElimLineColor(ids[i]);
		SurfColor(GetRValue(lc), GetGValue(lc), GetBValue(lc), 220);
		SurfFill(tx, ty + HudScalePx(4, sc), tx + HudScalePx(4, sc), ty + lh - HudScalePx(2, sc));
		SurfTextAt(g_hudFont, tx + HudScalePx(10, sc), ty, RGB(206, 206, 200), ElimLabel(ids[i]));
		const int vw = SurfTextWFont(g_hudFont, vals[i]);
		SurfTextAt(g_hudFont, x + panelW - padX - vw, ty, lc, vals[i]);
		ty += lh;
	}
}

void SpeedPaintHud() {
	const bool preview = HudMenuPage(13);
	if (!HudWantsDraw(g_optSpeed, 13)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame()) return;
	if (!MenuEnsureSurf()) return;
	SurfEnsureSpeedTimerFonts();
	if (!g_speedFontId) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_speedScale;

	const int spd = (int)(LocalHorizSpeed() + 0.5f);
	wchar_t num[16]{};
	swprintf_s(num, 16, L"%d", spd);
	const wchar_t* lab = UiText(UiId::Text_ba77560c, L"速度");
	const wchar_t* unit = L" u/s";
	const int numW = SurfTextWFont(g_speedFontId, num);
	const int unitW = g_hudSubFont ? SurfTextWFont(g_hudSubFont, unit) : 0;
	const int labW = g_hudSubFont ? SurfTextWFont(g_hudSubFont, lab) : 32;
	const int numH = g_speedFontTall > 0 ? g_speedFontTall + 2 : 28;
	const int labH = g_hudSubFontTall > 0 ? g_hudSubFontTall + 2 : HudScalePx(14, sc);
	COLORREF numCol = RGB(255, 236, 210);
	if (spd >= 300) numCol = RGB(255, 96, 88);
	else if (spd >= 240) numCol = RGB(255, 214, 96);
	else if (spd >= 180) numCol = RGB(130, 255, 168);

	if (g_speedTexture) {
		using namespace instrument;
		const int reserved = SurfTextWFont(g_speedFontId, L"8888");
		Size size = Fit({HudScalePx(272, sc), HudScalePx(50, sc)}, SpeedDigits,
			numW > reserved ? numW : reserved, numH);
		size = Fit(size, SpeedUnit, unitW, g_hudSubFontTall);
		int x = 0, y = 0;
		if (DrawPlate(Speed, &g_speedAbs, &g_speedOffX, &g_speedOffY, g_speedAlign, sw, sh, size, &x, &y)) {
			SurfTextAt(g_speedFontId, x + Px(size.w, SpeedDigits.right) - numW,
				CenterY(y, size, SpeedDigits, numH), numCol, num);
			if (g_hudSubFont)
				DrawCenter(x, y, size, SpeedUnit, g_hudSubFont, unitW, g_hudSubFontTall,
					RGB(225, 205, 181), unit);
			const int bx = x + Px(size.w, 7), by = y + Px(size.h, 77);
			HudSegGauge(bx, by, Px(size.w, 82), Px(size.h, 10), spd * 100 / 400, numCol, 10);
			return;
		}
	}

	const int layoutMainPx = HudScalePx(g_speedLayoutFont, sc);
	const int layoutSubPx = HudScalePx(20, sc);
	unsigned long layoutMainFont =
		HudAcquireLayoutFont(layoutMainPx, speedLayoutFontSlot, 800);
	unsigned long layoutSubFont =
		HudAcquireLayoutFont(layoutSubPx, speedLayoutSubFontSlot, 650);
	int layoutNumW = layoutMainFont ? SurfTextWFont(layoutMainFont, num) : numW;
	int layoutUnitW = layoutSubFont ? SurfTextWFont(layoutSubFont, unit) : 0;
	int layoutLabW = layoutSubFont ? SurfTextWFont(layoutSubFont, lab) : 32;
	const int layoutNumH = layoutMainPx + 2;
	const int layoutLabH = layoutSubPx + 2;

	const int padX = HudScalePx(14, sc);
	const int padY = HudScalePx(10, sc);
	const int barH = HudScalePx(6, sc);
	int inner = layoutNumW + layoutUnitW + HudScalePx(4, sc);
	if (layoutLabW > inner) inner = layoutLabW;
	if (inner < HudScalePx(96, sc)) inner = HudScalePx(96, sc);
	const int panelW = padX * 2 + inner;
	const int panelH = padY * 2 + layoutLabH + layoutNumH + HudScalePx(10, sc) + barH + HudScalePx(4, sc);

	int x = 0, y = 0;
	HudFinalizePos(&g_speedAbs, &g_speedOffX, &g_speedOffY, g_speedAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(255, 186, 72);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudTopAccent(x, y, panelW, accent, 2);
	HudCornerBrackets(x, y, panelW, panelH, HudScalePx(9, sc), accent, preview ? 190 : 110);

	const int tx = x + padX;
	int ty = y + padY + 2;
	if (g_hudSubFont) SurfTextAt(g_hudSubFont, tx, ty, RGB(255, 210, 150), lab);
	ty += layoutLabH;
	const int nx = x + panelW - padX - numW - unitW;
	SurfTextAt(g_speedFontId, nx, ty, numCol, num);
	if (g_hudSubFont && unitW > 0) {
		const int uy = ty + (numH - g_hudSubFontTall);
		SurfTextAt(g_hudSubFont, nx + numW + 2, uy > ty ? uy : ty, RGB(200, 180, 150), unit);
	}
	ty += numH + 6;
	const int barW = inner;
	const int pct = spd * 100 / 400;
	HudSegGauge(tx, ty, barW, barH, pct, numCol, 10);
	if (preview) {
		SurfColor(255, 186, 72, 170);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}

void TimerPaintHud() {
	const bool preview = HudMenuPage(14);
	if (!HudWantsDraw(g_optTimer, 14)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame()) return;
	if (!MenuEnsureSurf()) return;
	SurfEnsureSpeedTimerFonts();
	if (!g_timerFontId) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_timerScale;

	DWORD ms = RoundElapsedMs();
	if (preview && ms == 0 && !g_roundTiming) ms = 0;
	const int totalSec = (int)(ms / 1000);
	const int h = totalSec / 3600;
	const int m = (totalSec / 60) % 60;
	const int s = totalSec % 60;
	wchar_t num[20]{};
	if (h > 0)
		swprintf_s(num, 20, L"%d:%02d:%02d", h, m, s);
	else
		swprintf_s(num, 20, L"%02d:%02d", m, s);
	const wchar_t* lab = UiText(UiId::Text_33bb0588, L"回合时间");
	const int numW = SurfTextWFont(g_timerFontId, num);
	const int labW = g_hudSubFont ? SurfTextWFont(g_hudSubFont, lab) : 48;
	const int numH = g_timerFontTall > 0 ? g_timerFontTall + 2 : 24;
	const int labH = g_hudSubFontTall > 0 ? g_hudSubFontTall + 2 : 14;

	if (g_timerTexture) {
		using namespace instrument;
		const int reserved = SurfTextWFont(g_timerFontId, L"88:88:88");
		Size size = Fit({HudScalePx(226, sc), HudScalePx(56, sc)}, TimerDigits,
			numW > reserved ? numW : reserved, numH);
		if (g_hudSubFont) size = Fit(size, TimerLabel, labW + 8, g_hudSubFontTall);
		int x = 0, y = 0;
		if (DrawPlate(Timer, &g_timerAbs, &g_timerOffX, &g_timerOffY, g_timerAlign, sw, sh, size, &x, &y)) {
			const COLORREF green = RGB(120, 230, 150);
			if (g_hudSubFont) {
				const int labelY = CenterY(y, size, TimerLabel, g_hudSubFontTall);
				const int labelX = CenterX(x, size, TimerLabel, labW);
				if (g_roundTiming) {
					SurfColor(120, 230, 150, ((GetTickCount() / 500) & 1) ? 240 : 80);
					SurfFill(labelX - 7, labelY + 4, labelX - 3, labelY + 8);
				}
				SurfTextAt(g_hudSubFont, labelX, labelY, RGB(176, 230, 190), lab);
			}
			DrawCenter(x, y, size, TimerDigits, g_timerFontId, numW, numH, RGB(230, 255, 236), num);
			HudSegGauge(x + Px(size.w, 10), y + Px(size.h, 85), Px(size.w, 79),
				HudScalePx(2, sc), (totalSec % 60) * 100 / 59, green, 12);
			return;
		}
	}

	const int layoutMainPx = HudScalePx(g_timerLayoutFont, sc);
	const int layoutSubPx = HudScalePx(20, sc);
	unsigned long layoutMainFont =
		HudAcquireLayoutFont(layoutMainPx, timerLayoutFontSlot, 800);
	unsigned long layoutSubFont =
		HudAcquireLayoutFont(layoutSubPx, timerLayoutSubFontSlot, 650);
	int layoutNumW = layoutMainFont ? SurfTextWFont(layoutMainFont, num) : numW;
	int layoutLabW = layoutSubFont ? SurfTextWFont(layoutSubFont, lab) : 48;
	const int layoutNumH = layoutMainPx + 2;
	const int layoutLabH = layoutSubPx + 2;

	const int padX = HudScalePx(14, sc);
	const int padY = HudScalePx(10, sc);
	const int barH = 4;
	int inner = layoutNumW;
	if (layoutLabW > inner) inner = layoutLabW;
	if (inner < HudScalePx(104, sc)) inner = HudScalePx(104, sc);
	const int panelW = padX * 2 + inner;
	const int panelH = padY * 2 + layoutLabH + layoutNumH + HudScalePx(8, sc) + barH + HudScalePx(2, sc);

	int x = 0, y = 0;
	HudFinalizePos(&g_timerAbs, &g_timerOffX, &g_timerOffY, g_timerAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(120, 230, 150);
	const bool running = g_roundTiming;
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudSideAccent(x, y, panelH, accent, 3);
	HudCornerBrackets(x, y, panelW, panelH, 8, accent, preview ? 180 : 100);

	const int tx = x + padX + 5;
	int ty = y + padY;
	if (g_hudSubFont) {
		const bool blink = running && ((GetTickCount() / 500) & 1);
		if (running) {
			SurfColor(120, 230, 150, blink ? 240 : 80);
			SurfFill(tx - 8, ty + 4, tx - 4, ty + 8);
		}
		SurfTextAt(g_hudSubFont, tx, ty, RGB(176, 230, 190), lab);
	}
	ty += layoutLabH;
	const int nx = x + panelW - padX - numW;
	SurfTextAt(g_timerFontId, nx, ty, RGB(230, 255, 236), num);
	ty += numH + 4;
	const int barW = inner;
	const int pct = (totalSec % 60) * 100 / 59;
	HudSegGauge(tx, ty, barW, barH, pct, accent, 12);
	if (preview) {
		SurfColor(120, 230, 150, 170);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}
