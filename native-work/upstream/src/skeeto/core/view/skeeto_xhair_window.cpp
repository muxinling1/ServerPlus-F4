#include "view/skeeto_xhair_window.h"
#include "hud/ammo/skeeto_overlay_window.h"
#include "shared/skeeto_runtime.h"

#include <gdiplus.h>
#include <cstring>

extern HWND g_gameHwnd;

static std::atomic<HWND> g_xhairHwnd{nullptr};
static const wchar_t* kXhairClass = L"SkeetoXhairWnd";
static std::atomic_bool g_xhairParked{false};
static std::atomic_bool g_xhairOsShown{false};
static bool g_xhairParkedOffscreen = false;
static int g_xhairLastWin = 0;
static int g_xhairLastX = 0x7fffffff;
static int g_xhairLastY = 0x7fffffff;
static int g_xhairLastSig = 0;

HWND XhairWindowHandle() {
	return g_xhairHwnd.load(std::memory_order_relaxed);
}

bool XhairWindowParked() {
	return g_xhairParked.load(std::memory_order_relaxed);
}

void XhairWindowSetParked(bool parked) {
	g_xhairParked.store(parked, std::memory_order_relaxed);
}

void XhairLogFocus(const char* why) {
	HWND fg = GetForegroundWindow();
	char fgClass[64]{}, focClass[64]{}, capClass[64]{};
	if (fg)
		GetClassNameA(fg, fgClass, (int)sizeof(fgClass));
	GUITHREADINFO gi{};
	gi.cbSize = sizeof(gi);
	HWND focus = nullptr, cap = nullptr;
	DWORD flags = 0;
	if (g_gameHwnd) {
		const DWORD tid = GetWindowThreadProcessId(g_gameHwnd, nullptr);
		if (tid && GetGUIThreadInfo(tid, &gi)) {
			focus = gi.hwndFocus;
			cap = gi.hwndCapture;
			flags = gi.flags;
		}
	}
	if (focus)
		GetClassNameA(focus, focClass, (int)sizeof(focClass));
	if (cap)
		GetClassNameA(cap, capClass, (int)sizeof(capClass));
	Log("input-focus %s fg=%p/%s focus=%p/%s cap=%p/%s xhwnd=%p xpark=%d shown=%d flags=0x%X",
		why ? why : "?",
		(void*)fg, fgClass[0] ? fgClass : "-",
		(void*)focus, focClass[0] ? focClass : "-",
		(void*)cap, capClass[0] ? capClass : "-",
		(void*)XhairWindowHandle(), g_xhairParked ? 1 : 0, g_xhairOsShown ? 1 : 0, flags);
}

static void XhairForwardToGame(UINT msg, WPARAM wp, LPARAM lp) {
	if (g_gameHwnd && IsWindow(g_gameHwnd))
		PostMessageW(g_gameHwnd, msg, wp, lp);
}

static LRESULT CALLBACK XhairWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_PAINT: {
		PAINTSTRUCT ps{};
		BeginPaint(hwnd, &ps);
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_ERASEBKGND:
		return 1;
	case WM_NCHITTEST:
		return HTTRANSPARENT;
	case WM_MOUSEACTIVATE:
		return MA_NOACTIVATE;
	case WM_LBUTTONDOWN:
	case WM_LBUTTONUP:
	case WM_RBUTTONDOWN:
	case WM_RBUTTONUP:
	case WM_MBUTTONDOWN:
	case WM_MBUTTONUP:
	case WM_XBUTTONDOWN:
	case WM_XBUTTONUP: {
		static int s_mouseHit = 0;
		if (s_mouseHit < 16) {
			++s_mouseHit;
			Log("xhair WndProc mouse=0x%X (click-through FAILED) shown=%d",
				msg, g_xhairOsShown ? 1 : 0);
			XhairLogFocus("mouse-hit");
		}
		if (msg == WM_LBUTTONUP || msg == WM_RBUTTONUP
			|| msg == WM_MBUTTONUP || msg == WM_XBUTTONUP)
			XhairForwardToGame(msg, wp, 0);
		return 0;
	}
	case WM_KEYDOWN:
	case WM_KEYUP:
	case WM_SYSKEYDOWN:
	case WM_SYSKEYUP: {
		static int s_keyHit = 0;
		if (s_keyHit < 16) {
			++s_keyHit;
			Log("xhair WndProc key=0x%X vk=%u (click-through FAILED) shown=%d",
				msg, (unsigned)wp, g_xhairOsShown ? 1 : 0);
			XhairLogFocus("key-hit");
		}
		XhairForwardToGame(msg, wp, lp);
		return 0;
	}
	case WM_CLOSE:
		Log("xhair WndProc WM_CLOSE — overlay got Alt+F4; forwarding to game");
		XhairLogFocus("close");
		XhairForwardToGame(WM_CLOSE, 0, 0);
		return 0;
	case WM_SYSCOMMAND:
		if ((wp & 0xFFF0) == SC_CLOSE) {
			Log("xhair WndProc SC_CLOSE — overlay got Alt+F4; forwarding to game");
			XhairLogFocus("sysclose");
			XhairForwardToGame(WM_SYSCOMMAND, wp, lp);
			return 0;
		}
		break;
	case WM_ACTIVATE:
	case WM_NCACTIVATE:
		if (LOWORD(wp) != WA_INACTIVE) {
			static int s_act = 0;
			if (s_act < 8) {
				++s_act;
				Log("xhair WndProc ACTIVATE msg=0x%X wp=%p", msg, (void*)wp);
				XhairLogFocus("activate");
			}
			return 0;
		}
		break;
	case WM_SETFOCUS: {
		static int s_sf = 0;
		if (s_sf < 8) {
			++s_sf;
			Log("xhair WndProc WM_SETFOCUS");
			XhairLogFocus("setfocus");
		}
		return 0;
	}
	default:
		return DefWindowProcW(hwnd, msg, wp, lp);
	}
	return DefWindowProcW(hwnd, msg, wp, lp);
}

void XhairEnsureWindow(int (*wantSize)(), HWND (*findGameWindow)()) {
	XhairGdiplusInit();
	if (g_xhairHwnd && IsWindow(g_xhairHwnd)) return;
	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = XhairWndProc;
	wc.hInstance = GetModuleHandleW(nullptr);
	wc.lpszClassName = kXhairClass;
	wc.hCursor = nullptr;
	RegisterClassExW(&wc);
	const int win = wantSize();
	if (!g_gameHwnd)
		g_gameHwnd = findGameWindow();
	// hwndParent MUST be null (owner on another thread attaches input queues).
	g_xhairHwnd = CreateWindowExW(
		WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
		kXhairClass, L"",
		WS_POPUP,
		0, 0, win, win,
		nullptr, nullptr, wc.hInstance, nullptr);
	if (!g_xhairHwnd) {
		Log("xhair ERROR: CreateWindowEx failed err=%lu", GetLastError());
		return;
	}
	SetWindowPos(g_xhairHwnd, HWND_TOPMOST, 0, 0, 0, 0,
		SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_HIDEWINDOW);
	g_xhairOsShown = false;
	g_xhairParkedOffscreen = true;
	Log("xhair window hwnd=%p (ui thread, no owner)", (void*)XhairWindowHandle());
}

void XhairUiHide() {
	if (!g_xhairHwnd || !IsWindow(g_xhairHwnd))
		return;
	if (!g_xhairOsShown && g_xhairParkedOffscreen)
		return;
	SetWindowPos(g_xhairHwnd, nullptr, 0, 0, 0, 0,
		SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
	g_xhairOsShown = false;
	g_xhairParkedOffscreen = true;
	g_xhairLastX = 0x7fffffff;
	g_xhairLastY = 0x7fffffff;
}

void XhairUiDestroyWindow(const char* why) {
	HWND hwnd = g_xhairHwnd;
	g_xhairHwnd = nullptr;
	g_xhairOsShown = false;
	g_xhairParkedOffscreen = false;
	g_xhairLastX = 0x7fffffff;
	g_xhairLastY = 0x7fffffff;
	if (hwnd && IsWindow(hwnd)) {
		DestroyWindow(hwnd);
		if (why && why[0])
			Log("xhair window destroyed (%s)", why);
	}
}

bool XhairWindowPresent(int win, POINT pt, int sig, bool force, XhairWindowDraw draw) {
	if (!force && g_xhairOsShown && !g_xhairParkedOffscreen && g_xhairLastWin == win
		&& g_xhairLastX == pt.x && g_xhairLastY == pt.y && g_xhairLastSig == sig)
		return true;

	Gdiplus::Bitmap bmp(win, win, PixelFormat32bppPARGB);
	Gdiplus::Graphics gfx(&bmp);
	gfx.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
	gfx.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
	gfx.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
	gfx.Clear(Gdiplus::Color(0, 0, 0, 0));
	draw(gfx, (float)win * 0.5f, (float)win * 0.5f);

	Gdiplus::BitmapData bd{};
	Gdiplus::Rect lockRc(0, 0, win, win);
	if (bmp.LockBits(&lockRc, Gdiplus::ImageLockModeRead, PixelFormat32bppPARGB, &bd) != Gdiplus::Ok)
		return false;

	BITMAPINFO bmi{};
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = win;
	bmi.bmiHeader.biHeight = -win;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	void* bits = nullptr;
	HDC screen = GetDC(nullptr);
	HDC mem = CreateCompatibleDC(screen);
	HBITMAP dib = CreateDIBSection(mem, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
	HGDIOBJ old = SelectObject(mem, dib);
	if (bits && bd.Scan0) {
		const int dstStride = win * 4;
		for (int yy = 0; yy < win; ++yy)
			memcpy((BYTE*)bits + yy * dstStride, (const BYTE*)bd.Scan0 + yy * bd.Stride, dstStride);
	}
	bmp.UnlockBits(&bd);

	SIZE sz{ win, win };
	POINT srcPt{ 0, 0 };
	BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
	// ULW_ALPHA: DWM hit-tests non-zero alpha. HTTRANSPARENT is the backstop (docs §13).
	UpdateLayeredWindow(g_xhairHwnd, screen, &pt, &sz, mem, &srcPt, 0, &bf, ULW_ALPHA);
	g_xhairLastWin = win;
	g_xhairLastX = pt.x;
	g_xhairLastY = pt.y;
	g_xhairLastSig = sig;
	g_xhairParkedOffscreen = false;

	SelectObject(mem, old);
	DeleteObject(dib);
	DeleteDC(mem);
	ReleaseDC(nullptr, screen);
	return true;
}

void XhairWindowShow() {
	if (!g_xhairOsShown) {
		SetWindowPos(g_xhairHwnd, HWND_TOPMOST, 0, 0, 0, 0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
		g_xhairOsShown = true;
	}
}

void XhairWindowFinish() {
	if (g_xhairHwnd && IsWindow(g_xhairHwnd))
		XhairUiDestroyWindow("ui thread exit");
	else {
		g_xhairHwnd = nullptr;
		g_xhairOsShown = false;
		g_xhairParkedOffscreen = false;
	}
}

void XhairWindowResetAfterJoin() {
	g_xhairParked = false;
	g_xhairOsShown = false;
	g_xhairParkedOffscreen = false;
}
