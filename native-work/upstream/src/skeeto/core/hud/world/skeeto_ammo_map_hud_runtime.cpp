#include "hud/ammo/skeeto_weapon_capacity.h"
#include "hud/world/skeeto_ammo_map_hud_runtime.h"

#include "hud/satellite/skeeto_hud.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "hud/ammo/skeeto_overlay_frame.h"

#include <cstdio>

// Ammo / ammo-gfx / upgrade-ammo HUD paint. Settings + clamp live here; bus calls paint entry points only.


// Position / font helpers (hud.cpp split).
void AmmoHudResetPos() {
	g_ammoHudAbs = false;
	g_ammoHudOffX = 0;
	g_ammoHudOffY = 0;
}

void UpgradeAmmoHudResetPos() {
	g_upgradeAmmoHudAbs = false;
	g_upgradeAmmoHudAlign = 4;
	g_upgradeAmmoHudOffX = 0;
	g_upgradeAmmoHudOffY = 0;
}
void AmmoHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_ammoHudAbs, &g_ammoHudOffX, &g_ammoHudOffY, 0, dx, dy);
}

void UpgradeAmmoHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_upgradeAmmoHudAbs, &g_upgradeAmmoHudOffX, &g_upgradeAmmoHudOffY,
		g_upgradeAmmoHudAlign, dx, dy);
}

void ClampAmmoSegHud() {
	ClampHudAbsCoord(g_ammoSegAbs, &g_ammoSegOffX, &g_ammoSegOffY, 0, 7680);
}

void ClampAmmoGfxHud() {
	if (g_ammoGfxStyle < 0 || g_ammoGfxStyle > 3 || g_ammoGfxStyle == 2) g_ammoGfxStyle = 0;
	if (g_ammoGfxPos < 0) g_ammoGfxPos = 0;
	if (g_ammoGfxPos > 3) g_ammoGfxPos = 3;
	if (g_ammoGfxScale < 50) g_ammoGfxScale = 50;
	if (g_ammoGfxScale > 200) g_ammoGfxScale = 200;
	ClampAmmoSegHud();
}

void AmmoHudPaintHud() {
	const bool preview = HudMenuPage(21);
	if (!preview && IdleSwapHudQuietActive()) return;
	const bool wantPri = g_optAmmoHud || preview || (HudLayoutSubPage() && g_optAmmoHud);
	// Secondary magazine can show alone — not tied to primary ammo HUD.
	if (!wantPri && !g_optAmmoHudSecClip && !(HudLayoutSubPage() && g_optAmmoHudSecClip)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	ClampAmmoHud();
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_ammoHudScale;
	// Same base as the adjustable font: layout_font used to freeze panel size while
	// draw ignored scale, so 整体% and Shift 字号 could leave text tiny or stuck.
	g_ammoHudLayoutFont = g_ammoHudFont;
	const int mainPx = HudScalePx(g_ammoHudFont, sc);
	const int smPx = HudScalePx(HudSmLayoutBase(g_ammoHudFont), sc);
	static SurfOwnedHudFont ammoMainFont;
	static SurfOwnedHudFont ammoSmallFont;
	constexpr int fontFlags = kFontFlagAntiAlias | kFontFlagDropShadow;
	const unsigned long mainFont = SurfAcquireOwnedHudFont(ammoMainFont, mainPx, 800, fontFlags);
	if (!mainFont) return;
	const unsigned long smFont = SurfAcquireOwnedHudFont(ammoSmallFont, smPx, 650, fontFlags);
	const int mainFontTall = ammoMainFont.px;
	const int smFontTall = smFont ? ammoSmallFont.px : 0;

	int clip = -1, ammo = -1, secClip = -1;
	int priWepIdx = 0, secWepIdx = 0;
	const int local = EngLocal();
	if (local > 0) {
		void* me = EntGet(local);
		if (EntReadable(me)) {
			// Inventory topology is comparatively slow-changing. Reuse the bounded
			// Team HUD gear cache instead of resolving all 16 weapon handles and
			// network class names every Paint. Active-weapon changes invalidate the
			// local slot immediately; clip/reserve values remain freshly sampled below.
			static int s_ownerEnt = 0;
			static int s_activeHandle = 0;
			int activeHandle = 0;
			if (g_offActiveWeapon >= 0 && g_offActiveWeapon <= 0x4000) {
				int* ph = (int*)((uint8_t*)me + g_offActiveWeapon);
				if (PtrCommitted(ph)) activeHandle = *ph;
			}
			if (s_ownerEnt != local || s_activeHandle != activeHandle) {
				if (local <= 32)
					g_teamHudGearCache[local].nextReadAt = 0;
				s_ownerEnt = local;
				s_activeHandle = activeHandle;
			}
			TeamHudSlot tmp{};
			if (local <= 32)
				TeamHudReadWepsCached(me, local, &tmp, 100u);
			else
				TeamHudReadWeps(me, &tmp);
			const int activeIdx = activeHandle ? EntIndexFromHandle(activeHandle) : 0;
			// Identity stays cached; refresh only the held gun's numbers each Paint.
			if (wantPri && activeIdx > 0 && activeIdx == tmp.priWepIdx
				&& TeamHudIsPrimary(tmp.wep) && TeamHudIsGun(tmp.wep)) {
				TeamHudReadGunAmmo(me, tmp.priWepIdx, tmp.wep, &tmp.clip, &tmp.ammo);
				priWepIdx = tmp.priWepIdx;
				clip = tmp.clip;
				ammo = tmp.ammo;
			} else if (g_optAmmoHudSecClip && activeIdx > 0 && activeIdx == tmp.sideWepIdx
				&& TeamHudIsGun(tmp.side)) {
				TeamHudReadGunAmmo(me, tmp.sideWepIdx, tmp.side, &tmp.sideClip, nullptr);
				secClip = tmp.sideClip;
				secWepIdx = tmp.sideWepIdx;
			}
		}
	}
	if (preview || HudLayoutPeer(g_optAmmoHud, 21) || (HudLayoutSubPage() && g_optAmmoHudSecClip)) {
		if (wantPri && clip < 0) { clip = 32; ammo = 180; priWepIdx = 1; }
		if (g_optAmmoHudSecClip && secClip < 0) secClip = 15;
	}
	const bool drawPri = wantPri && clip >= 0;
	const bool drawSec = g_optAmmoHudSecClip && secClip >= 0;
	if (!drawPri && !drawSec) return;

	wchar_t clipBuf[8]{};
	wchar_t ammoBuf[12]{};
	wchar_t secBuf[16]{};
	if (drawPri) {
		swprintf_s(clipBuf, 8, L"%d", clip);
		if (ammo >= 0 && !g_optAmmoHudClipOnly)
			swprintf_s(ammoBuf, 12, L"/ %d", ammo);
	}
	if (drawSec)
		swprintf_s(secBuf, 16, drawPri ? L"  %d" : L"%d", secClip);

	const int maxClip = drawPri ? WepClipCapResolve(priWepIdx) : 0;
	COLORREF clipCol = AmmoHudClipColor(drawPri ? clip : -1, maxClip);
	COLORREF ammoCol = (ammo == 0) ? RGB(255, 150, 96) : RGB(168, 186, 198);
	const int secMaxClip = drawSec ? (secWepIdx > 0 ? WepClipCapResolve(secWepIdx) : 15) : 0;
	const COLORREF secCol = AmmoHudClipColor(secClip, secMaxClip, RGB(140, 190, 220));

	const int clipW = (drawPri && clipBuf[0]) ? SurfTextWFont(mainFont, clipBuf) : 0;
	const int ammoW = (ammoBuf[0] && smFont) ? SurfTextWFont(smFont, ammoBuf) : 0;
	const unsigned long secFont = drawPri ? (smFont ? smFont : mainFont) : mainFont;
	const int secW = (secBuf[0] && secFont) ? SurfTextWFont(secFont, secBuf) : 0;

	const int gap = HudScalePx(8, sc);
	const int panelW = clipW + (ammoW ? gap + ammoW : 0) + secW;
	const int panelH = mainFontTall + HudScalePx(8, sc);

	if (!g_ammoHudAbs) {
		g_ammoHudOffX = sw / 2 + 48;
		g_ammoHudOffY = sh / 2 + 36;
		g_ammoHudAbs = true;
	}
	int x = 0, y = 0;
	HudPlaceAbs(sw, sh, panelW > 0 ? panelW : 40, panelH, g_ammoHudOffX, g_ammoHudOffY, &x, &y);

	int cx = x;
	if (drawPri && clipBuf[0]) {
		SurfTextAt(mainFont, cx, y, clipCol, clipBuf);
		cx += clipW;
		if (ammoBuf[0] && smFont) {
			int ay = y + (mainFontTall - smFontTall);
			if (ay < y) ay = y;
			SurfTextAt(smFont, cx + gap, ay, ammoCol, ammoBuf);
			cx += gap + ammoW;
		}
		const int uy = y + mainFontTall + 1;
		const int cr = GetRValue(clipCol), cg = GetGValue(clipCol), cb = GetBValue(clipCol);
		SurfColor(cr, cg, cb, 150);
		SurfFill(x, uy, x + clipW, uy + HudScalePx(2, sc));
	}
	if (drawSec && secBuf[0] && secFont) {
		int ay = y;
		if (drawPri && smFont && secFont == smFont) {
			ay = y + (mainFontTall - smFontTall);
			if (ay < y) ay = y;
		}
		SurfTextAt(secFont, cx, ay, secCol, secBuf);
	}
	if (preview) {
		SurfColor(80, 230, 255, 180);
		SurfOutline(x - HudScalePx(6, sc), y - HudScalePx(4, sc), x + panelW + HudScalePx(6, sc), y + panelH + HudScalePx(4, sc));
	}
}

static void UpgradeAmmoFillDisc(int cx, int cy, int r, int rr, int gg, int bb, int aa) {
	if (r < 1) return;
	SurfColor(rr, gg, bb, aa);
	for (int y = -r; y <= r; ++y) {
		int span = 0;
		const int y2 = y * y;
		const int r2 = r * r;
		while (span * span + y2 <= r2)
			++span;
		if (span <= 0) continue;
		SurfFill(cx - (span - 1), cy + y, cx + span, cy + y + 1);
	}
}

// Paint-thread. Primary weapon RecvProp only; no entity-table walk.
static void UpgradeAmmoDrawFlame(int cx, int cy, int sc) {
	const int h = HudScalePx(22, sc);
	const int maxW = HudScalePx(12, sc);
	for (int i = 0; i < h; ++i) {
		const int fromTop = i;
		const int w = 2 + (fromTop * (maxW - 2)) / (h > 1 ? h : 1);
		const int y = cy - h / 2 + i;
		const int a = 230 - fromTop * 4;
		if (fromTop < h * 2 / 5)
			SurfColor(255, 210, 70, a > 40 ? a : 40);
		else if (fromTop < h * 3 / 4)
			SurfColor(255, 140, 40, a > 40 ? a : 40);
		else
			SurfColor(255, 70, 36, a > 40 ? a : 40);
		SurfFill(cx - w / 2, y, cx + (w + 1) / 2, y + 1);
	}
	SurfColor(255, 245, 180, 220);
	SurfFill(cx - HudScalePx(2, sc), cy - HudScalePx(4, sc),
		cx + HudScalePx(2, sc), cy + HudScalePx(6, sc));
}

static void UpgradeAmmoDrawBurst(int cx, int cy, int sc) {
	const int core = HudScalePx(6, sc);
	UpgradeAmmoFillDisc(cx, cy, core + HudScalePx(2, sc), 255, 170, 40, 80);
	UpgradeAmmoFillDisc(cx, cy, core, 255, 220, 80, 230);
	UpgradeAmmoFillDisc(cx, cy, HudScalePx(3, sc), 255, 250, 210, 240);
	const int ray = HudScalePx(10, sc);
	const int t = HudScalePx(2, sc) > 1 ? HudScalePx(2, sc) : 1;
	SurfColor(255, 196, 64, 220);
	SurfFill(cx - ray, cy - t / 2, cx + ray + 1, cy + (t + 1) / 2);
	SurfFill(cx - t / 2, cy - ray, cx + (t + 1) / 2, cy + ray + 1);
	const int d = (ray * 70) / 100;
	SurfFill(cx - d, cy - d, cx - d + t + 1, cy + d + 1);
	SurfFill(cx + d - t, cy - d, cx + d + 1, cy + d + 1);
	SurfFill(cx - d, cy - d, cx + d + 1, cy - d + t + 1);
	SurfFill(cx - d, cy + d - t, cx + d + 1, cy + d + 1);
}

static void UpgradeAmmoDrawLaser(int cx, int cy, int sc) {
	const int bodyW = HudScalePx(7, sc);
	const int bodyH = HudScalePx(10, sc);
	const int beam = HudScalePx(12, sc);
	const int x0 = cx - HudScalePx(8, sc);
	SurfColor(70, 88, 104, 230);
	SurfFill(x0, cy - bodyH / 2, x0 + bodyW, cy + (bodyH + 1) / 2);
	SurfColor(160, 190, 210, 220);
	SurfFill(x0 + 1, cy - bodyH / 2 + 1, x0 + bodyW - 1, cy - bodyH / 2 + HudScalePx(2, sc) + 1);
	const int lens = x0 + bodyW;
	UpgradeAmmoFillDisc(lens, cy, HudScalePx(3, sc), 255, 48, 48, 240);
	UpgradeAmmoFillDisc(lens, cy, HudScalePx(1, sc), 255, 210, 210, 255);
	const int t = HudScalePx(2, sc) > 1 ? HudScalePx(2, sc) : 1;
	SurfColor(255, 56, 56, 200);
	SurfFill(lens, cy - t / 2, lens + beam, cy + (t + 1) / 2);
	SurfColor(255, 110, 110, 90);
	SurfFill(lens, cy - t - 1, lens + beam, cy - t / 2);
	SurfFill(lens, cy + (t + 1) / 2, lens + beam, cy + t + 1);
}


// Independent ammo graphic HUDs (style: off/seg/arc/bar). Not tied to AmmoHud number panel.
static void AmmoGfxHealthRgb(float frac, int* rr, int* gg, int* bb) {
	if (frac < 0.f) frac = 0.f;
	if (frac > 1.f) frac = 1.f;
	if (frac >= 0.55f) {
		const float t = (1.f - frac) / 0.45f;
		*rr = 255; *gg = 255; *bb = (int)(255.f * (1.f - t) + 0.5f);
	} else {
		const float t = frac / 0.55f;
		*rr = 255; *gg = (int)(255.f * t + 0.5f); *bb = 0;
	}
}

// Segment cells: stepped thresholds (same yellowTh/redTh as AmmoHudClipColor), healthy = white.
static void AmmoGfxSegRgb(int clip, int maxClip, int* rr, int* gg, int* bb) {
	if (maxClip <= 0) maxClip = clip > 0 ? clip : 1;
	int yellowTh = (maxClip * 20 + 99) / 100;
	int redTh = (maxClip * 10 + 99) / 100;
	if (yellowTh < 1) yellowTh = 1;
	if (redTh < 1) redTh = 1;
	if (clip <= redTh) { *rr = 255; *gg = 72; *bb = 72; }
	else if (clip <= yellowTh) { *rr = 255; *gg = 196; *bb = 72; }
	else { *rr = 255; *gg = 255; *bb = 255; }
}

static bool AmmoGfxSampleClip(int* outClip, int* outMax) {
	*outClip = -1; *outMax = 0;
	const int local = EngLocal();
	if (local <= 0) return false;
	void* me = EntGet(local);
	if (!EntReadable(me)) return false;
	// Same active-weapon invalidation as AmmoHudPaintHud: gear cache is 100ms,
	// but graphic ammo must follow primary↔side swaps immediately.
	static int s_ownerEnt = 0;
	static int s_activeHandle = 0;
	int activeHandle = 0;
	if (g_offActiveWeapon >= 0 && g_offActiveWeapon <= 0x4000) {
		int* ph = (int*)((uint8_t*)me + g_offActiveWeapon);
		if (PtrCommitted(ph)) activeHandle = *ph;
	}
	if (s_ownerEnt != local || s_activeHandle != activeHandle) {
		if (local <= 32)
			g_teamHudGearCache[local].nextReadAt = 0;
		s_ownerEnt = local;
		s_activeHandle = activeHandle;
	}
	TeamHudSlot tmp{};
	if (local <= 32)
		TeamHudReadWepsCached(me, local, &tmp, 100u);
	else
		TeamHudReadWeps(me, &tmp);

	int activeIdx = 0;
	if (activeHandle)
		activeIdx = EntIndexFromHandle(activeHandle);

	int wepIdx = 0;
	int kind = TW_None;
	// Follow active weapon: primary gun vs pistol/magnum. Melee / throwable → no bar.
	if (activeIdx > 0 && activeIdx == tmp.sideWepIdx && TeamHudIsGun(tmp.side)) {
		wepIdx = tmp.sideWepIdx;
		kind = tmp.side;
	} else if (activeIdx > 0 && activeIdx == tmp.priWepIdx && TeamHudIsGun(tmp.wep)) {
		wepIdx = tmp.priWepIdx;
		kind = tmp.wep;
	} else if (activeIdx <= 0 && TeamHudIsGun(tmp.wep) && tmp.priWepIdx > 0) {
		wepIdx = tmp.priWepIdx;
		kind = tmp.wep;
	} else {
		return false;
	}

	int clip = -1;
	TeamHudReadGunAmmo(me, wepIdx, kind, &clip, nullptr);
	*outClip = clip;
	*outMax = WepClipCapResolve(wepIdx, kind);
	if (*outMax < 1) *outMax = 1;
	return clip >= 0;
}

void AmmoSegHudResetPos() {
	g_ammoSegAbs = false;
	g_ammoSegOffX = 0;
	g_ammoSegOffY = 0;
}

void AmmoSegHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_ammoSegAbs, &g_ammoSegOffX, &g_ammoSegOffY, 0, dx, dy);
}

static bool AmmoGfxPaintGate(bool preview) {
	if (!preview && IdleSwapHudQuietActive()) return false;
	if (!g_run.load(std::memory_order_relaxed)) return false;
	if (!SkeetoFeaturesOn()) return false;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return false;
	if (!MenuEnsureSurf()) return false;
	return true;
}

void AmmoBarHudPaint() {
	const bool preview = HudMenuPage(kMenuPageAmmoGfxHud);
	if (!preview && g_ammoGfxStyle != 3) return;
	if (preview && g_ammoGfxStyle != 3) return;
	if (!AmmoGfxPaintGate(preview)) return;
	ClampAmmoGfxHud();

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int sc = g_ammoGfxScale;

	int clip = -1, maxClip = 0;
	if (!AmmoGfxSampleClip(&clip, &maxClip)) {
		if (preview) { clip = 18; maxClip = 30; }
		else return;
	}
	float frac = maxClip > 0 ? (float)clip / (float)maxClip : 0.f;
	if (frac < 0.f) frac = 0.f;
	if (frac > 1.f) frac = 1.f;
	int fr = 255, fg = 255, fb = 255;
	AmmoGfxHealthRgb(frac, &fr, &fg, &fb);

	const int cx0 = sw / 2, cy0 = sh / 2;
	const int gap = HudScalePx(34, sc);
	const int thick = HudScalePx(7, sc);
	const int barLen = HudScalePx(52, sc);
	const int pos = g_ammoGfxPos;
	const bool vert = (pos == 2 || pos == 3); // left/right = vertical bar

	int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	if (pos == 3) { // right: vertical, deplete top->bottom (fill at bottom)
		x0 = cx0 + gap; y0 = cy0 - barLen / 2;
		x1 = x0 + thick; y1 = y0 + barLen;
	} else if (pos == 2) { // left
		x1 = cx0 - gap; y0 = cy0 - barLen / 2;
		x0 = x1 - thick; y1 = y0 + barLen;
	} else if (pos == 0) { // up: horizontal, deplete left->right (fill at right)
		y1 = cy0 - gap; x0 = cx0 - barLen / 2;
		y0 = y1 - thick; x1 = x0 + barLen;
	} else { // down
		y0 = cy0 + gap; x0 = cx0 - barLen / 2;
		y1 = y0 + thick; x1 = x0 + barLen;
	}

	// Dark trough
	SurfColor(40, 46, 56, 230);
	SurfFill(x0, y0, x1, y1);
	SurfColor(22, 26, 32, 240);
	SurfOutline(x0, y0, x1, y1);

	const int fillAmt = (int)(frac * (float)barLen + 0.5f);
	if (fillAmt > 0) {
		SurfColor(fr, fg, fb, 255);
		if (vert) {
			// remaining ammo sits at bottom; empty grows from top
			SurfFill(x0, y1 - fillAmt, x1, y1);
		} else {
			// remaining ammo sits at right; empty grows from left
			SurfFill(x1 - fillAmt, y0, x1, y1);
		}
	}

	// Cursor tick at deplete frontier (slightly longer than thickness).
	SurfColor(frac > 0.001f ? fr : 255, frac > 0.001f ? fg : 64, frac > 0.001f ? fb : 48, 255);
	if (vert) {
		const int cy = (fillAmt > 0) ? (y1 - fillAmt) : y1;
		const int ext = 3;
		SurfLine(x0 - ext, cy, x1 + ext, cy);
		SurfLine(x0 - ext, cy - 1, x1 + ext, cy - 1);
	} else {
		const int cx = (fillAmt > 0) ? (x1 - fillAmt) : x0;
		const int ext = 3;
		SurfLine(cx, y0 - ext, cx, y1 + ext);
		SurfLine(cx - 1, y0 - ext, cx - 1, y1 + ext);
	}

	if (preview) {
		SurfColor(80, 230, 255, 160);
		SurfOutline(cx0 - HudScalePx(70, sc), cy0 - HudScalePx(70, sc),
			cx0 + HudScalePx(70, sc), cy0 + HudScalePx(70, sc));
	}
}

void AmmoSegHudPaint() {
	const bool preview = HudMenuPage(kMenuPageAmmoGfxHud);
	if (!preview && g_ammoGfxStyle != 1) return;
	if (preview && g_ammoGfxStyle != 1) return;
	if (!AmmoGfxPaintGate(preview)) return;
	ClampAmmoGfxHud();

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int sc = g_ammoGfxScale;

	int clip = -1, maxClip = 0;
	if (!AmmoGfxSampleClip(&clip, &maxClip)) {
		if (preview) { clip = 18; maxClip = 30; }
		else return;
	}
	int fr = 255, fg = 255, fb = 255;
	AmmoGfxSegRgb(clip, maxClip, &fr, &fg, &fb);

	float frac = maxClip > 0 ? (float)clip / (float)maxClip : 0.f;
	if (frac < 0.f) frac = 0.f;
	if (frac > 1.f) frac = 1.f;

	int cells = maxClip;
	if (cells > 50) cells = 50;
	if (cells < 1) cells = 1;
	int lit;
	if (maxClip > 50)
		lit = (int)(frac * 50.f + 0.5f);
	else
		lit = clip;
	if (lit < 0) lit = 0;
	if (lit > cells) lit = cells;
	const int cols = (cells + 9) / 10;
	const int cell = HudScalePx(7, sc);
	const int gapC = HudScalePx(2, sc);
	const int colGap = HudScalePx(3, sc);
	const int gridW = cols * cell + (cols - 1) * colGap;
	const int rowsFull = 10;
	const int gridH = rowsFull * cell + (rowsFull - 1) * gapC;

	if (!g_ammoSegAbs) {
		// Default: right of crosshair (same visual as former pos==3).
		g_ammoSegOffX = sw / 2 + HudScalePx(34, sc);
		g_ammoSegOffY = sh / 2 - gridH / 2;
		if (g_ammoSegOffX < 0) g_ammoSegOffX = 0;
		if (g_ammoSegOffY < 0) g_ammoSegOffY = 0;
		g_ammoSegAbs = true;
	}
	int ox = 0, oy = 0;
	HudPlaceAbs(sw, sh, gridW, gridH, g_ammoSegOffX, g_ammoSegOffY, &ox, &oy);

	for (int i = 0; i < cells; ++i) {
		const int col = i / 10;
		const int row = i % 10;
		const int x = ox + col * (cell + colGap);
		const int y = oy + row * (cell + gapC);
		if (i < lit) {
			SurfColor(fr, fg, fb, 255);
			SurfFill(x, y, x + cell, y + cell);
		} else {
			SurfColor(40, 48, 58, 160);
			SurfFill(x, y, x + cell, y + cell);
			SurfColor(70, 80, 95, 200);
			SurfOutline(x, y, x + cell, y + cell);
		}
	}

	if (preview) {
		SurfColor(80, 230, 255, 160);
		SurfOutline(ox - 4, oy - 4, ox + gridW + 4, oy + gridH + 4);
	}
}

void AmmoGfxHudPaint() {
	AmmoBarHudPaint();
	AmmoSegHudPaint();
}

void HudOverlayAmmoArcPaint() {
	int offX = 0, offY = 0, scale = 100, side = 3;
	bool preview = false;
	if (!HudOverlayGetAmmoArcConfig(&offX, &offY, &scale, &side, &preview)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	int clip = -1, maxClip = 0;
	if (!AmmoGfxSampleClip(&clip, &maxClip)) {
		if (!preview) return;
		clip = 18;
		maxClip = 30;
	}
	float frac = maxClip > 0 ? (float)clip / (float)maxClip : 0.f;
	if (frac < 0.f) frac = 0.f;
	if (frac > 1.f) frac = 1.f;
	int red = 255, green = 255, blue = 255;
	AmmoGfxHealthRgb(frac, &red, &green, &blue);

	const int radius = HudScalePx(46, scale);
	const int thick = HudScalePx(8, scale);
	const float pi = 3.14159265f;
	// Rotate the whole original right-side layout, including its 76px circle-center
	// offset. Menu offsets are additional translation, not the circle's base anchor.
	const int centerGap = 76;
	offX += side == 2 ? -centerGap : side == 3 ? centerGap : 0;
	offY += side == 1 ? -centerGap : side == 0 ? centerGap : 0;
	const float center = side == 1 ? -pi * 0.5f : side == 2 ? pi : side == 3 ? 0.f : pi * 0.5f;
	const float a0 = center - pi * 0.28f;
	const float a1 = center + pi * 0.28f;
	HudOverlaySetAmmoArc(sw, sh, offX, offY, radius, thick, a0, a1, frac,
		clip, maxClip, red, green, blue, preview);
}

// =============================================================================
// Graphic reload progress HUD — full ring + center rifle bullet (independent of FireGate).
// =============================================================================
void HudOverlayReloadRingPaint() {
	int offX = 0, offY = 0, radius = 44;
	bool preview = false;
	if (!HudOverlayGetReloadRingConfig(&offX, &offY, &radius, &preview)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	static bool s_wasReloading = false;
	static DWORD s_holdUntil = 0;
	bool reloading = false;
	float frac = 0.f;
	const bool sampled = ReloadProgressSample(&reloading, &frac, nullptr);
	const DWORD now = GetTickCount();
	if (sampled && reloading) {
		s_wasReloading = true;
		s_holdUntil = 0;
	} else if (s_wasReloading) {
		s_wasReloading = false;
		s_holdUntil = now + 120;
		frac = 1.f;
	}
	const bool hold = s_holdUntil != 0 && (LONG)(s_holdUntil - now) > 0;
	if (hold) frac = 1.f;
	else if (!reloading) s_holdUntil = 0;
	bool show = (sampled && reloading) || hold;
	if (preview && !show) {
		show = true;
		frac = 0.58f;
	}
	if (!show) return;
	if (frac < 0.f) frac = 0.f;
	if (frac > 1.f) frac = 1.f;
	const int thick = (radius <= 36) ? 3 : (radius <= 48) ? 4 : (radius <= 64) ? 5 : (radius <= 96) ? 6 : 7;
	HudOverlaySetReloadRing(sw, sh, offX, offY, radius, thick, frac, preview);
}


void UpgradeAmmoHudPaint() {
	const bool preview = HudMenuPage(kMenuPageUpgradeAmmoHud);
	if (!HudWantsDraw(g_optUpgradeAmmoHud, kMenuPageUpgradeAmmoHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	if (!preview && IdleSwapHudQuietActive()) return;

	bool inc = false;
	bool exp = false;
	bool laser = false;
	const int local = EngLocal();
	if (local > 0 && g_offUpgradeBitVec >= 0 && g_offUpgradeBitVec <= 0x4000) {
		void* me = EntGet(local);
		if (EntReadable(me)) {
			TeamHudSlot tmp{};
			if (local <= 32)
				TeamHudReadWepsCached(me, local, &tmp, 100u);
			else
				TeamHudReadWeps(me, &tmp);
			const int wepIdx = tmp.priWepIdx;
			if (wepIdx > 0 && wepIdx < 2048 && TeamHudIsGun(tmp.wep)) {
				void* wep = EntGet(wepIdx);
				if (EntReadable(wep) && EntNetworkable(wepIdx)) {
					int* pb = (int*)((uint8_t*)wep + g_offUpgradeBitVec);
					if (PtrCommitted(pb)) {
						const int bits = *pb;
						inc = (bits & 1) != 0;
						exp = (bits & 2) != 0;
						laser = (bits & 4) != 0;
					}
				}
			}
		}
	}
	if (preview || (!inc && !exp && !laser
		&& HudLayoutPeer(g_optUpgradeAmmoHud, kMenuPageUpgradeAmmoHud))) {
		inc = true;
		exp = true;
		laser = true;
	}
	if (!inc && !exp && !laser) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 160 || sh < 120) return;
	const int sc = HudClampScale(g_upgradeAmmoHudScale);
	const int icon = HudScalePx(28, sc);
	const int gap = HudScalePx(8, sc);
	int n = 0;
	if (inc) ++n;
	if (exp) ++n;
	if (laser) ++n;
	const int panelW = n * icon + (n > 1 ? (n - 1) * gap : 0);
	const int panelH = icon;
	if (!g_upgradeAmmoHudAbs) {
		g_upgradeAmmoHudOffX = sw / 2 - panelW - HudScalePx(56, sc);
		g_upgradeAmmoHudOffY = sh / 2 + HudScalePx(36, sc);
		if (g_upgradeAmmoHudOffX < 0) g_upgradeAmmoHudOffX = 0;
		if (g_upgradeAmmoHudOffY < 0) g_upgradeAmmoHudOffY = 0;
		g_upgradeAmmoHudAbs = true;
	}
	int x = 0, y = 0;
	HudPlaceAbs(sw, sh, panelW, panelH, g_upgradeAmmoHudOffX, g_upgradeAmmoHudOffY, &x, &y);
	int cx = x + icon / 2;
	const int cy = y + icon / 2;
	if (inc) {
		UpgradeAmmoDrawFlame(cx, cy, sc);
		cx += icon + gap;
	}
	if (exp) {
		UpgradeAmmoDrawBurst(cx, cy, sc);
		cx += icon + gap;
	}
	if (laser)
		UpgradeAmmoDrawLaser(cx, cy, sc);
}

