#pragma once

#include <Windows.h>

struct MainUiLayoutSlot;
struct MainUiButton { int x0, y0, x1, y1, action; };

// All slider caches and drag previews belong to Paint.
void MainUiPlaybackDrag(const MainUiButton* buttons, int count, int action, int x, bool final);
void MainUiPlaybackCancelDrag();
void MainUiSetCvarSlider(const MainUiLayoutSlot& slot, unsigned revision, float fraction, int direction,
	bool throttled, bool final);
void MainUiDrawPlaybackSlider(int id, int pressed, int x, int y, int w, int h,
	unsigned long font, COLORREF color, COLORREF accent, bool enabled);
void MainUiDrawCvarSlider(const MainUiLayoutSlot& slot, unsigned revision, int x, int y, int w, int h,
	unsigned long font, COLORREF color, COLORREF accent);
