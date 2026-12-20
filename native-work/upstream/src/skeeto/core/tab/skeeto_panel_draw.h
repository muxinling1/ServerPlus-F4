#pragma once
#include <cstdio>

#include <Windows.h>

inline constexpr int kPsBgN = 6, kPsBgCustom = 5, kPsAccentN = 5, kPsTextN = 4, kPsBorderN = 3;

struct PanelStyle {
	int bg;          // background preset 0..kPsBgCustom (custom RGB can be set in the console)
	int alpha;       // background opacity percent, 60..100
	int accent;      // accent + highlight pair preset
	int text;        // text color preset
	int border;      // 0 none, 1 thin, 2 thick
	bool zebra;      // alternate row stripe
	int cr, cg, cb;  // custom background RGB (settable by panel-specific console command)
};
struct PanelStyleColors {
	int bodyR, bodyG, bodyB, headR, headG, headB, rowR, rowG, rowB, bgA;
	int accR, accG, accB;  // accent: top rule, group header, active tab, chips
	int hiR, hiG, hiB;     // highlight: best values / own row
	COLORREF text;
	int edge, edgeA;       // outer ring px (0/1/2) and its alpha
	bool zebra;
};

int HudScalePxPanel(int base, int scalePct, bool resScale);
void PanelStyleSave(FILE* file, const char* prefix, const PanelStyle& style);
bool PanelStyleLoadLine(const char* line, const char* prefix, PanelStyle* style);
void PanelStyleResolve(const PanelStyle& style, PanelStyleColors* colors);
void PanelStyleDrawFrame(const PanelStyleColors& style, int x0, int y0, int x1, int y1, int radius, int headBottom);
void TbFill(int x0, int y0, int x1, int y1, int r, int g, int b, int a);
void TbFillRound(int x0, int y0, int x1, int y1, int radius, int r, int g, int b, int a,
	bool top = true, bool bottom = true);
void TbText(unsigned long font, int x, int cy, int px, COLORREF color, const wchar_t* text);
int TbTextRight(unsigned long font, int x, int cy, int px, COLORREF color, const wchar_t* text);
void TbTextCenter(unsigned long font, int x, int cy, int px, COLORREF color, const wchar_t* text);
const wchar_t* TabCharTag(int character);
