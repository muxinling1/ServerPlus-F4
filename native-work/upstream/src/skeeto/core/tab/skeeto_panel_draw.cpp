#include "tab/skeeto_panel_draw.h"
#include "bus/helpers/skeeto_surf_helpers.h"

#include <cmath>

void TbFill(int x0, int y0, int x1, int y1, int r, int g, int b, int a) {
	if (x1 <= x0 || y1 <= y0 || a <= 0) return;
	SurfColor(r, g, b, a > 255 ? 255 : a);
	SurfFill(x0, y0, x1, y1);
}

// Rounded rectangle from non-overlapping strips (safe with translucent colors).
void TbFillRound(int x0, int y0, int x1, int y1, int rad, int r, int g, int b, int a,
	bool top, bool bottom) {
	if (x1 <= x0 || y1 <= y0 || a <= 0) return;
	int rr = rad;
	const int half = ((x1 - x0) < (y1 - y0) ? (x1 - x0) : (y1 - y0)) / 2;
	if (rr > half) rr = half;
	if (rr > 10) rr = 10;
	if (rr < 0) rr = 0;
	SurfColor(r, g, b, a > 255 ? 255 : a);
	const int midTop = top ? y0 + rr : y0;
	const int midBot = bottom ? y1 - rr : y1;
	if (midBot > midTop) SurfFill(x0, midTop, x1, midBot);
	for (int i = 0; i < rr; ++i) {
		const float dy = (float)rr - (float)i - 0.5f;
		const float dx = sqrtf((float)(rr * rr) - dy * dy);
		const int inset = rr - (int)(dx + 0.5f);
		if (top) SurfFill(x0 + inset, y0 + i, x1 - inset, y0 + i + 1);
		if (bottom) SurfFill(x0 + inset, y1 - 1 - i, x1 - inset, y1 - i);
	}
}

static int TbTextY(int cy, int px) { return cy - px / 2 - 1; }

void TbText(unsigned long font, int x, int cy, int px, COLORREF c, const wchar_t* t) {
	if (!font || !t || !t[0]) return;
	SurfTextAt(font, x, TbTextY(cy, px), c, t);
}

int TbTextRight(unsigned long font, int xr, int cy, int px, COLORREF c, const wchar_t* t) {
	if (!font || !t || !t[0]) return 0;
	const int w = SurfTextWFont(font, t);
	SurfTextAt(font, xr - w, TbTextY(cy, px), c, t);
	return w;
}

void TbTextCenter(unsigned long font, int xc, int cy, int px, COLORREF c, const wchar_t* t) {
	if (!font || !t || !t[0]) return;
	const int w = SurfTextWFont(font, t);
	SurfTextAt(font, xc - w / 2, TbTextY(cy, px), c, t);
}

// Shared panel background: optional outer ring, body, header band (style-driven).
void PanelStyleDrawFrame(const PanelStyleColors& ps, int x0, int y0, int x1, int y1, int rad, int headBottom) {
	if (ps.edge > 0)
		TbFillRound(x0 - ps.edge, y0 - ps.edge, x1 + ps.edge, y1 + ps.edge, rad + ps.edge, 255, 255, 255, ps.edgeA);
	TbFillRound(x0, y0, x1, y1, rad, ps.bodyR, ps.bodyG, ps.bodyB, ps.bgA);
	TbFillRound(x0, y0, x1, headBottom, rad, ps.headR, ps.headG, ps.headB, ps.bgA, true, false);
}
