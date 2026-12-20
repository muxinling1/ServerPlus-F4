#include "menu/shell/skeeto_menu_layout.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "bus/helpers/skeeto_surf_helpers.h"

int MenuSx(int x) { return g_menuOx + (int)(x * g_menuScale + 0.5f); }
int MenuSy(int y) { return g_menuOy + (int)(y * g_menuScale + 0.5f); }

int MenuDesignLineH() {
	const float s = g_menuScale > 0.01f ? g_menuScale : 1.f;
	const int px = g_menuFontTall > 0 ? g_menuFontTall : g_uiFont;
	int h = (int)(px / s + 0.5f) + 4;
	if (h < 18) h = 18;
	if (h > 42) h = 42;
	return h;
}

int MenuHintGap() {
	return (g_uiFont >= 24) ? 4 : 8;
}

int MenuFooterReserve() {
	return MenuDesignLineH() + 24;
}

void MenuNoteBottom(int designY) {
	if (designY > g_menuContentBottom)
		g_menuContentBottom = designY;
}

int MenuFrameDesignW() {
	return g_menuFrameDesignW > 0 ? g_menuFrameDesignW : kMenuDesignW;
}

int MenuTextDesignW(const wchar_t* text) {
	if (!text || !text[0]) return 0;
	const float s = g_menuScale > 0.01f ? g_menuScale : 1.f;
	return (int)(SurfTextW(text) / s + 0.5f);
}

void MenuNoteTextDesign(int designX, const wchar_t* text) {
	if (!text || !text[0]) return;
	const int r = designX + MenuTextDesignW(text);
	if (r > g_menuContentRight)
		g_menuContentRight = r;
}

void MenuCommitWidthFromContent() {
	const int rightPad = g_uiOutline ? 26 : 22;
	int w = g_menuContentRight + rightPad;
	if (g_menuContentRight < 80)
		w = kMenuDesignW;
	if (w < kMenuDesignW)
		w = kMenuDesignW;
	int maxW = kMenuDesignW;
	if (g_menuClientCw > 40 && g_menuScale > 0.01f) {
		maxW = (int)((g_menuClientCw - 2 * kMenuMargin) / g_menuScale);
		if (maxW < kMenuDesignW)
			maxW = kMenuDesignW;
	}
	if (w > maxW)
		w = maxW;
	g_menuFrameDesignW = w;
}

void MenuPlacePanelXY() {
	if (g_menuClientCw < 80 || g_menuClientCh < 80) {
		g_menuOx = 10;
		g_menuOy = 10;
		return;
	}
	if (g_uiAlignX <= 0) g_menuOx = kMenuMargin;
	else if (g_uiAlignX >= 2) g_menuOx = g_menuClientCw - g_menuW - kMenuMargin;
	else g_menuOx = (g_menuClientCw - g_menuW) / 2;
	if (g_uiAlignY <= 0) g_menuOy = kMenuMargin;
	else if (g_uiAlignY >= 2) g_menuOy = g_menuClientCh - g_menuH - kMenuMargin;
	else g_menuOy = (g_menuClientCh - g_menuH) / 2;
	if (g_menuOx < kMenuMargin) g_menuOx = kMenuMargin;
	if (g_menuOy < kMenuMargin) g_menuOy = kMenuMargin;
}