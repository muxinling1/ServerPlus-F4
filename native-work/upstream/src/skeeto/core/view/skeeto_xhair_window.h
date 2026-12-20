#pragma once

#include <Windows.h>

namespace Gdiplus { class Graphics; }
using XhairWindowDraw = void (*)(Gdiplus::Graphics&, float, float);

// Paint observes the HWND and owns the focus-parking decision.
HWND XhairWindowHandle();
bool XhairWindowParked();
void XhairWindowSetParked(bool parked);
void XhairLogFocus(const char* why);

// All native window operations run on the shared overlay UI thread.
void XhairEnsureWindow(int (*wantSize)(), HWND (*findGameWindow)());
bool XhairWindowPresent(int win, POINT screenPosition, int styleSignature, bool force, XhairWindowDraw draw);
void XhairWindowShow();
void XhairUiHide();
void XhairUiDestroyWindow(const char* why);
void XhairWindowFinish();
void XhairWindowResetAfterJoin();
