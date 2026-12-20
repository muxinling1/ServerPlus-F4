#include "hud/satellite/skeeto_supply_scan_hud.h"
#include "hud/satellite/skeeto_supply_scan_hud_bus_externs.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "navigation/skeeto_navigation.h"
#include <cstdio>
#include <cstring>

static unsigned SupplyScanIconLabel(int kind) {
	static const uint8_t map[kSupplyScanKindCount] = {
		1, 2, 3, 4, 5, 6, 7,
		11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29,
		31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
		32, 8, 35, 36, 37, 38
	};
	static_assert(sizeof(map) == kSupplyScanKindCount, "supply scan icon map");
	return kind >= 0 && kind < kSupplyScanKindCount ? map[kind] : 0;
}

void SupplyScanHudResetPos() {
	g_supplyScanHudAbs = false;
	g_supplyScanHudAlign = 1;
	g_supplyScanHudOffX = 28;
	g_supplyScanHudOffY = 88;
}
void ClampSupplyScanHud() {
	ClampHud6(&g_supplyScanHudAlign, &g_supplyScanHudOffX, &g_supplyScanHudOffY,
		&g_supplyScanHudFont, g_supplyScanHudAbs);
	g_supplyScanHudScale = HudClampScale(g_supplyScanHudScale);
}
void SupplyScanHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_supplyScanHudAbs, &g_supplyScanHudOffX, &g_supplyScanHudOffY,
		g_supplyScanHudAlign, dx, dy);
}

void SupplyScanHudPaint() {
	const bool preview = HudMenuPage(kMenuPageSupplyScanHud)
		|| HudLayoutPeer(g_optSupplyScanHud, kMenuPageSupplyScanHud);
	const bool live = g_supplyScanHudLive;
	if (!preview && !live) return;
	if (!MenuEnsureSurf()) return;
	ClampSupplyScanHud();
	constexpr int kSupplyScanHudMaxRows = 12;
	struct Row { int kind; int count; };
	Row rows[kSupplyScanHudMaxRows]{};
	int shown = 0;
	int hidden = 0;
	int total = 0;
	if (live) {
		for (int kind = 0; kind < kSupplyScanKindCount; ++kind) total += g_supplyScanHudCount[kind];
		for (int kind = 0; kind < kSupplyScanKindCount && shown < kSupplyScanHudMaxRows; ++kind) {
			if (!g_supplyScanHudCount[kind]) continue;
			rows[shown++] = { kind, (int)g_supplyScanHudCount[kind] };
		}
		hidden = g_supplyScanHudKinds - shown;
	} else {
		rows[0] = { 0, 2 };
		rows[1] = { 7, 1 };
		rows[2] = { 2, 4 };
		shown = 3;
		total = 7;
	}
	if (shown <= 0) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 640 || sh < 400) return;
	const int sc = g_supplyScanHudScale;
	const int tall = HudScalePx(g_supplyScanHudFont, sc);
	static SurfOwnedHudFont supplyScanFont;
	const unsigned long font = SurfAcquireOwnedHudFont(supplyScanFont, tall, 700, kFontFlagAntiAlias | kFontFlagDropShadow);
	if (!font) return;
	wchar_t header[64]{};
	swprintf_s(header, UiText(UiId::SupplyScanHudHeader, L"本次扫描  %d"), total);
	struct IconGeom { unsigned label; int w; int h; };
	IconGeom icons[kSupplyScanHudMaxRows]{};
	int iconColW = 0;
	int iconMaxH = 0;
	for (int i = 0; i < shown; ++i) {
		icons[i].label = SupplyScanIconLabel(rows[i].kind);
		if (!icons[i].label
			|| !skeeto_nav::SupplyIconSize(icons[i].label, sw, sh, (float)sc, &icons[i].w, &icons[i].h)) {
			icons[i].w = HudScalePx(18, sc);
			icons[i].h = HudScalePx(12, sc);
		}
		if (icons[i].w < 1) icons[i].w = 1;
		if (icons[i].h < 1) icons[i].h = 1;
		if (icons[i].w > iconColW) iconColW = icons[i].w;
		if (icons[i].h > iconMaxH) iconMaxH = icons[i].h;
	}
	const int gap = HudScalePx(10, sc);
	const int rowH = (iconMaxH > tall ? iconMaxH : tall) + HudScalePx(6, sc);
	int nameW = SurfTextWFont(font, header);
	wchar_t counts[kSupplyScanHudMaxRows][8]{};
	for (int i = 0; i < shown; ++i) {
		const wchar_t* name = UiText(kSupplyScanKinds[rows[i].kind].nameId, kSupplyScanKinds[rows[i].kind].name);
		const int w = SurfTextWFont(font, name);
		if (w > nameW) nameW = w;
		swprintf_s(counts[i], L"%d", rows[i].count);
		const int cw = SurfTextWFont(font, counts[i]);
		if (cw + HudScalePx(36, sc) > nameW) nameW = cw + HudScalePx(36, sc);
	}
	wchar_t more[32]{};
	if (hidden > 0) {
		swprintf_s(more, UiText(UiId::SupplyScanHudMore, L"还有 %d 种"), hidden);
		const int w = SurfTextWFont(font, more);
		if (w > nameW) nameW = w;
	}
	const int pad = HudScalePx(12, sc);
	const int textX = pad + iconColW + gap;
	int panelW = pad + textX + nameW + HudScalePx(28, sc);
	int panelH = pad * 2 + tall + HudScalePx(8, sc) + rowH * shown + (hidden > 0 ? tall + HudScalePx(4, sc) : 0);
	if (panelW < 64) panelW = 64;
	if (panelH < 32) panelH = 32;
	if (panelW > sw) panelW = sw;
	if (panelH > sh) panelH = sh;
	int x = 0, y = 0;
	HudFinalizePos(&g_supplyScanHudAbs, &g_supplyScanHudOffX, &g_supplyScanHudOffY,
		g_supplyScanHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(126, 214, 228);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudTopAccent(x, y, panelW, accent, 2);
	HudCornerBrackets(x, y, panelW, panelH, HudScalePx(9, sc), accent, 170);
	SurfColor(126, 214, 228, 210);
	SurfFill(x, y + 2, x + HudScalePx(3, sc), y + panelH - 2);
	SurfTextAt(font, x + pad, y + pad, accent, header);
	int rowY = y + pad + tall + HudScalePx(6, sc);
	for (int i = 0; i < shown; ++i) {
		SurfColor(255, 255, 255, 16);
		SurfFill(x + pad, rowY, x + panelW - pad, rowY + rowH - HudScalePx(4, sc));
		rowY += rowH;
	}
	SurfFillFlush();
	SurfDrawColorInvalidate();
	rowY = y + pad + tall + HudScalePx(6, sc);
	for (int i = 0; i < shown; ++i) {
		const int ix = x + pad + (iconColW - icons[i].w) / 2;
		const int iy = rowY + (rowH - icons[i].h) / 2;
		if (!icons[i].label
			|| !skeeto_nav::DrawSupplyIcon(icons[i].label, ix, iy, icons[i].w, icons[i].h)) {
			SurfColor(126, 214, 228, 80);
			SurfFill(ix, iy, ix + icons[i].w, iy + icons[i].h);
		}
		rowY += rowH;
	}
	SurfFillFlush();
	SurfClearTexture();
	SurfDrawColorInvalidate();
	rowY = y + pad + tall + HudScalePx(6, sc);
	const int nameColX = x + textX;
	for (int i = 0; i < shown; ++i) {
		const wchar_t* name = UiText(kSupplyScanKinds[rows[i].kind].nameId, kSupplyScanKinds[rows[i].kind].name);
		const int textY = rowY + (rowH - tall) / 2;
		SurfTextAt(font, nameColX, textY, RGB(236, 244, 246), name);
		const int cw = SurfTextWFont(font, counts[i]);
		SurfTextAt(font, x + panelW - pad - cw, textY, accent, counts[i]);
		rowY += rowH;
	}
	if (hidden > 0)
		SurfTextAt(font, x + pad, rowY, RGB(180, 198, 206), more);
}

