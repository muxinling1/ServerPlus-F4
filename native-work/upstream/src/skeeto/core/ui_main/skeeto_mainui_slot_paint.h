#pragma once

#include <atomic>
#include <Windows.h>

struct MainUiLayoutSlot;
struct MainUiSlotPaintState {
	const unsigned long (&fonts)[4];
	const int (&fontPx)[4];
	const std::atomic_bool& underlay;
	bool mouseMode;
	int focus;
	int pressed;
	int backdrop;
	unsigned textRevision;
};

void MainUiPaintSlot(const MainUiLayoutSlot& slot, const MainUiSlotPaintState& paint, int id,
	int x, int y, int w, int h, int hoverId, int fontOverride, const wchar_t* titleOverride);

// Existing Paint-owned sources of slot presentation data.
int MainUiAddonsRead();
COLORREF MainUiBackdropColor(COLORREF accent);
void MainUiServerPresentation(const MainUiLayoutSlot& slot, const wchar_t** name,
	const wchar_t** details, unsigned* version);
