#pragma once

#include <Windows.h>
#include <atomic>

struct HudLayerSnapshot;

void XhairGdiplusInit();
bool XhairGdiplusReady();
void XhairGdiplusShutdown();

// The Surface texture bake borrows the overlay session until it finishes with GDI+.
struct XhairGdiBorrow {
	bool live;
	XhairGdiBorrow();
	~XhairGdiBorrow();
	XhairGdiBorrow(const XhairGdiBorrow&) = delete;
	XhairGdiBorrow& operator=(const XhairGdiBorrow&) = delete;
};

// The overlay UI thread owns presentation and its retry timer.
void HudLayerPresent(const HudLayerSnapshot& frame, HWND& gameWindow, HWND (*findGameWindow)(),
	const std::atomic_bool& wantShown, std::atomic_bool& canDraw);
void HudLayerDestroyPresentation();
void HudLayerCancelRenderRetry();
bool HudLayerConsumeRenderRetry(const MSG& msg);
