#include "tab/skeeto_panel_draw.h"

#include <cstring>

// Presets: body + header band + alternate row, then accent/highlight/text.
// Keep the panels dark but give each background and stripe a visible hue difference.
static const unsigned char kPsBgRgb[kPsBgCustom][9] = {
	{ 12, 16, 24, 25, 33, 47, 36, 48, 66 }, // 石板蓝灰
	{ 2, 3, 5, 23, 25, 32, 38, 42, 52 },    // 纯黑
	{ 4, 15, 44, 15, 35, 81, 22, 48, 104 }, // 深蓝
	{ 23, 7, 45, 47, 18, 76, 58, 26, 94 },  // 深紫
	{ 4, 26, 19, 14, 48, 37, 19, 63, 46 },  // 墨绿
};
static const unsigned char kPsAccentRgb[kPsAccentN][6] = {
	{ 64, 208, 164, 255, 190, 70 },   // 青绿 + 琥珀
	{ 80, 168, 255, 255, 210, 90 },   // 天蓝 + 金
	{ 170, 136, 255, 255, 138, 196 }, // 紫罗兰 + 粉
	{ 255, 128, 72, 255, 224, 96 },   // 橙红 + 明黄
	{ 214, 222, 236, 96, 216, 255 },  // 银白 + 青
};
static const unsigned char kPsTextRgb[kPsTextN][3] = {
	{ 236, 240, 246 }, { 255, 255, 255 }, { 248, 236, 214 }, { 196, 202, 214 },
};
static int PsClamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Paint: table lookups on the cached struct only.
void PanelStyleResolve(const PanelStyle& st, PanelStyleColors* o) {
	const int bg = PsClamp(st.bg, 0, kPsBgCustom);
	if (bg == kPsBgCustom) {
		o->bodyR = PsClamp(st.cr, 0, 255);
		o->bodyG = PsClamp(st.cg, 0, 255);
		o->bodyB = PsClamp(st.cb, 0, 255);
		o->headR = PsClamp(o->bodyR + 10, 0, 255);
		o->headG = PsClamp(o->bodyG + 12, 0, 255);
		o->headB = PsClamp(o->bodyB + 15, 0, 255);
		const int shade = (o->bodyR + o->bodyG + o->bodyB) / 3 < 128 ? 30 : -30;
		o->rowR = PsClamp(o->bodyR + shade, 0, 255);
		o->rowG = PsClamp(o->bodyG + shade, 0, 255);
		o->rowB = PsClamp(o->bodyB + shade, 0, 255);
	} else {
		const unsigned char* c = kPsBgRgb[bg];
		o->bodyR = c[0]; o->bodyG = c[1]; o->bodyB = c[2];
		o->headR = c[3]; o->headG = c[4]; o->headB = c[5];
		o->rowR = c[6]; o->rowG = c[7]; o->rowB = c[8];
	}
	o->bgA = PsClamp(st.alpha, 60, 100) * 255 / 100;
	const unsigned char* a = kPsAccentRgb[PsClamp(st.accent, 0, kPsAccentN - 1)];
	o->accR = a[0]; o->accG = a[1]; o->accB = a[2];
	o->hiR = a[3]; o->hiG = a[4]; o->hiB = a[5];
	const unsigned char* t = kPsTextRgb[PsClamp(st.text, 0, kPsTextN - 1)];
	o->text = RGB(t[0], t[1], t[2]);
	o->edge = PsClamp(st.border, 0, kPsBorderN - 1);
	o->edgeA = o->edge == 2 ? o->bgA / 5 : o->bgA / 10;
	o->zebra = st.zebra;
}

void PanelStyleSave(FILE* f, const char* pre, const PanelStyle& st) {
	fprintf(f, "%sbg=%d\n%sbg_rgb=%d,%d,%d\n%saccent=%d\n%stext=%d\n%sborder=%d\n%szebra=%d\n",
		pre, st.bg, pre, st.cr, st.cg, st.cb, pre, st.accent, pre, st.text, pre, st.border, pre, st.zebra ? 1 : 0);
}

// true = the line belongs to this panel's style prefix (consumed even if unknown).
bool PanelStyleLoadLine(const char* line, const char* pre, PanelStyle* st) {
	const size_t n = strlen(pre);
	if (strncmp(line, pre, n) != 0) return false;
	const char* k = line + n;
	int v = 0, r = 0, g = 0, b = 0;
	if (sscanf(k, "bg_rgb=%d,%d,%d", &r, &g, &b) == 3) {
		st->cr = PsClamp(r, 0, 255);
		st->cg = PsClamp(g, 0, 255);
		st->cb = PsClamp(b, 0, 255);
	} else if (sscanf(k, "bg=%d", &v) == 1) st->bg = PsClamp(v, 0, kPsBgCustom);
	else if (sscanf(k, "accent=%d", &v) == 1) st->accent = PsClamp(v, 0, kPsAccentN - 1);
	else if (sscanf(k, "text=%d", &v) == 1) st->text = PsClamp(v, 0, kPsTextN - 1);
	else if (sscanf(k, "border=%d", &v) == 1) st->border = PsClamp(v, 0, kPsBorderN - 1);
	else if (sscanf(k, "zebra=%d", &v) == 1) st->zebra = v != 0;
	return true;
}
