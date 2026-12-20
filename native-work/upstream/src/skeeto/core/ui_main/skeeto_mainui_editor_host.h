#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include "ui_main/skeeto_mainui_layout_types.h"

struct MainUiEditorView {
    int width;
    int height;
    unsigned long bodyFont;
    int fontPx[4];
};

extern HWND g_gameHwnd;
HWND FindGameWindow();

// Saved layout and live controls belong to the Paint host.
bool MainUiEditorCopyLayout(MainUiLayoutSlot (&draft)[kMainUiLayoutMax], int& count, bool& decor);
void MainUiEditorApplyLayout(const MainUiLayoutSlot (&draft)[kMainUiLayoutMax], int count, bool decor, bool resetBackdrop);
void MainUiEditorEnterHome();
void MainUiEditorLeaveHome();
void MainUiSettingsChanged();
void MainUiEditorInvalidateText();
int MainUiEditorButtonLimit();
int MainUiEditorBackdrop();
bool MainUiEditorUnderlay();
int MainUiEditorFocus();
void MainUiEditorSetFocus(int action);
int MainUiFocusStep(int direction);
bool MainUiMouse(int* x, int* y);
int MainUiHit(int x, int y);
void MainUiSound(bool select);

MainUiEditorView MainUiEditorGetView();
void MainUiEditorClearHits();
void MainUiEditorAddHit(int x0, int y0, int x1, int y1, int action);
bool MainUiEditorResizeHit(int action, int x, int y);
COLORREF MainUiAccentColor();
COLORREF MainUiSlotColor(int preset);
const wchar_t* MainUiSlotTitle(const MainUiLayoutSlot& slot);
unsigned long MainUiElementFont(int pixels);
int MainUiElementPixels(const MainUiLayoutSlot& slot, float scale);
void MainUiText(unsigned long font, int x, int y, COLORREF color, const wchar_t* text, int width,
    unsigned contentVersion = 0, int* drawnWidth = nullptr);
