#include "hud/ammo/skeeto_overlay_window.h"
#include "hud/ammo/skeeto_overlay_render.h"
#include "shared/skeeto_runtime.h"

#include <gdiplus.h>
#include <new>

static ULONG_PTR g_gdiplusToken = 0;
static std::atomic_bool g_gdiplusOk{false};
static SRWLOCK g_xhairGdiLock = SRWLOCK_INIT;

void XhairGdiplusInit() {
	if (g_gdiplusOk) return;
	AcquireSRWLockExclusive(&g_xhairGdiLock);
	if (!g_gdiplusOk && g_run.load(std::memory_order_acquire)) {
		Gdiplus::GdiplusStartupInput in;
		g_gdiplusOk = (Gdiplus::GdiplusStartup(&g_gdiplusToken, &in, nullptr) == Gdiplus::Ok);
		Log("xhair gdiplus=%d", g_gdiplusOk ? 1 : 0);
	}
	ReleaseSRWLockExclusive(&g_xhairGdiLock);
}

// Only the infrequent HUD texture bake borrows the UI's GDI+ session.
// Its scope ends before texture upload / any Source call; no per-frame lock.
XhairGdiBorrow::XhairGdiBorrow() {
	AcquireSRWLockShared(&g_xhairGdiLock);
	live = g_run.load(std::memory_order_acquire) && g_gdiplusOk.load();
}

XhairGdiBorrow::~XhairGdiBorrow() {
	ReleaseSRWLockShared(&g_xhairGdiLock);
}

bool XhairGdiplusReady() {
	return g_gdiplusOk.load();
}

void XhairGdiplusShutdown() {
	AcquireSRWLockExclusive(&g_xhairGdiLock);
	if (g_gdiplusOk) {
		Gdiplus::GdiplusShutdown(g_gdiplusToken);
		g_gdiplusOk = false; g_gdiplusToken = 0;
	}
	ReleaseSRWLockExclusive(&g_xhairGdiLock);
}

struct HudLayerSurface {
	HWND hwnd = nullptr;
	HDC dc = nullptr;
	HBITMAP dib = nullptr;
	HGDIOBJ previous = nullptr;
	BYTE* bits = nullptr;
	Gdiplus::Bitmap* bitmap = nullptr;
	int width = 0, height = 0;
	int lastX = 0x7fffffff, lastY = 0x7fffffff;
	bool shown = false;
};

static const wchar_t* kHudLayerClass = L"SkeetoHudLayerWnd";

static LRESULT CALLBACK HudLayerWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_PAINT: {
		PAINTSTRUCT ps{};
		BeginPaint(hwnd, &ps);
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_ERASEBKGND: return 1;
	case WM_NCHITTEST: return HTTRANSPARENT;
	case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
	default: return DefWindowProcW(hwnd, msg, wp, lp);
	}
}

static void HudLayerReleaseBitmap(HudLayerSurface& layer) {
	if (layer.bitmap) {
		layer.bitmap->~Bitmap();
		::operator delete(layer.bitmap);
		layer.bitmap = nullptr;
	}
	if (layer.dc && layer.previous) {
		SelectObject(layer.dc, layer.previous);
		layer.previous = nullptr;
	}
	if (layer.dib) { DeleteObject(layer.dib); layer.dib = nullptr; }
	if (layer.dc) { DeleteDC(layer.dc); layer.dc = nullptr; }
	layer.bits = nullptr;
	layer.width = layer.height = 0;
}

static void HudLayerDestroyWindow(HudLayerSurface& layer) {
	HWND hwnd = layer.hwnd;
	layer.hwnd = nullptr;
	layer.shown = false;
	layer.lastX = layer.lastY = 0x7fffffff;
	if (hwnd && IsWindow(hwnd)) DestroyWindow(hwnd);
	HudLayerReleaseBitmap(layer);
}

static bool HudLayerEnsureWindow(HudLayerSurface& layer) {
	if (layer.hwnd && IsWindow(layer.hwnd)) return true;
	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = HudLayerWndProc;
	wc.hInstance = GetModuleHandleW(nullptr);
	wc.lpszClassName = kHudLayerClass;
	wc.hCursor = nullptr;
	RegisterClassExW(&wc);
	layer.hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW
		| WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
		kHudLayerClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, wc.hInstance, nullptr);
	if (!layer.hwnd) return false;
	SetWindowPos(layer.hwnd, HWND_TOPMOST, 0, 0, 0, 0,
		SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_HIDEWINDOW);
	layer.shown = false;
	return true;
}

static bool HudLayerEnsureBitmap(HudLayerSurface& layer, int width, int height) {
	if (width < 1 || height < 1 || width > 1024 || height > 1024) return false;
	if (layer.bitmap && layer.width == width && layer.height == height) return true;
	HudLayerReleaseBitmap(layer);
	HDC screen = GetDC(nullptr);
	if (!screen) return false;
	layer.dc = CreateCompatibleDC(screen);
	BITMAPINFO bmi{};
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	void* bits = nullptr;
	if (layer.dc)
		layer.dib = CreateDIBSection(layer.dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
	if (layer.dib && layer.dc)
		layer.previous = SelectObject(layer.dc, layer.dib);
	if (!layer.dib || !layer.dc || !bits || !layer.previous || layer.previous == HGDI_ERROR) {
		ReleaseDC(nullptr, screen);
		HudLayerReleaseBitmap(layer);
		return false;
	}
	layer.bits = (BYTE*)bits;
	layer.width = width;
	layer.height = height;
	void* bitmapStorage = ::operator new(sizeof(Gdiplus::Bitmap), std::nothrow);
	if (bitmapStorage)
		layer.bitmap = ::new (bitmapStorage) Gdiplus::Bitmap(width, height, width * 4,
			PixelFormat32bppPARGB, layer.bits);
	ReleaseDC(nullptr, screen);
	if (!layer.bitmap || layer.bitmap->GetLastStatus() != Gdiplus::Ok) {
		HudLayerReleaseBitmap(layer);
		return false;
	}
	return true;
}

static void HudLayerHide(HudLayerSurface& layer) {
	if (!layer.hwnd || !layer.shown) return;
	if (SetWindowPos(layer.hwnd, nullptr, 0, 0, 0, 0,
		SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER))
		layer.shown = false;
}

static UINT_PTR g_hudLayerRenderRetryTimerId = 0; // UI thread queue timer
static HudLayerSurface g_ammoArcLayer{};
static HudLayerSurface g_reloadRingLayer{};
static HudLayerSurface g_fireGateLayer{};
static bool HudLayerPush(HudLayerSurface& layer, HudLayerKind kind, const HudLayerSnapshot& frame,
	const HudLayerBounds& bounds, HWND& gameWindow, HWND (*findGameWindow)()) {
	if (!HudLayerEnsureWindow(layer) || !HudLayerEnsureBitmap(layer, bounds.width, bounds.height)) return false;
	Gdiplus::Graphics gfx(layer.bitmap);
	if (!HudLayerRender(gfx, kind, frame, bounds)) return false;
	if (!gameWindow || !IsWindow(gameWindow)) gameWindow = findGameWindow();
	if (!gameWindow) return false;
	POINT origin{ 0, 0 };
	if (!ClientToScreen(gameWindow, &origin)) return false;
	POINT dst{ origin.x + bounds.left, origin.y + bounds.top };
	SIZE size{ bounds.width, bounds.height };
	POINT src{ 0, 0 };
	BLENDFUNCTION blend{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
	HDC screen = GetDC(nullptr);
	if (!screen) return false;
	const BOOL pushed = UpdateLayeredWindow(layer.hwnd, screen, &dst, &size,
		layer.dc, &src, 0, &blend, ULW_ALPHA);
	ReleaseDC(nullptr, screen);
	if (!pushed) return false;
	if (!layer.shown || layer.lastX != dst.x || layer.lastY != dst.y) {
		if (!SetWindowPos(layer.hwnd, HWND_TOPMOST, dst.x, dst.y, bounds.width, bounds.height,
			SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW)) return false;
		layer.shown = true;
	}
	layer.lastX = dst.x;
	layer.lastY = dst.y;
	return true;
}

void HudLayerDestroyPresentation() {
	HudLayerDestroyWindow(g_ammoArcLayer);
	HudLayerDestroyWindow(g_reloadRingLayer);
	HudLayerDestroyWindow(g_fireGateLayer);
}

void HudLayerPresent(const HudLayerSnapshot& frame, HWND& gameWindow, HWND (*findGameWindow)(),
	const std::atomic_bool& wantShown, std::atomic_bool& canDraw) {
	HWND fg = GetForegroundWindow();
	const bool canShow = wantShown.load(std::memory_order_acquire)
		&& gameWindow && fg == gameWindow && canDraw.load(std::memory_order_acquire);
	HudLayerSurface* layers[3] = { &g_ammoArcLayer, &g_reloadRingLayer, &g_fireGateLayer };
	const bool shown[3] = { frame.ammoRoute && frame.ammoShow, frame.reloadRoute && frame.reloadShow, frame.fireRoute && frame.fireShow };
	const HudLayerKind kinds[3] = { HudLayerKind::Ammo, HudLayerKind::Reload, HudLayerKind::FireGate };
	static HudLayerSnapshot lastRendered[3]{}; // UI thread only; no engine data access
	static POINT lastOrigin[3]{};
	POINT origin{};
	const bool haveOrigin = gameWindow && ClientToScreen(gameWindow, &origin);
	for (int i = 0; i < 3; ++i) {
		if (!canShow || !shown[i]) { HudLayerHide(*layers[i]); continue; }
		if (layers[i]->shown && haveOrigin && origin.x == lastOrigin[i].x && origin.y == lastOrigin[i].y
			&& HudLayerRenderEqual(lastRendered[i], frame, kinds[i])) continue;
		HudLayerBounds bounds{};
		if (!HudLayerCalcBounds(frame, kinds[i], &bounds)) { HudLayerHide(*layers[i]); continue; }
		if (!HudLayerPush(*layers[i], kinds[i], frame, bounds, gameWindow, findGameWindow)) {
			canDraw.store(false, std::memory_order_release);
			for (auto* layer : layers) { HudLayerHide(*layer); HudLayerReleaseBitmap(*layer); }
			// A transient layered-window/GDI failure must not disable these HUDs
			// until the next DLL load. Retry on this owner thread at a bounded rate.
			if (XhairGdiplusReady() && !g_hudLayerRenderRetryTimerId)
				g_hudLayerRenderRetryTimerId = SetTimer(nullptr, 0, 5000, nullptr);
			return;
		}
		lastRendered[i] = frame;
		lastOrigin[i] = origin;
	}
}

void HudLayerCancelRenderRetry() {
	if (g_hudLayerRenderRetryTimerId) {
		KillTimer(nullptr, g_hudLayerRenderRetryTimerId);
		g_hudLayerRenderRetryTimerId = 0;
	}
}

bool HudLayerConsumeRenderRetry(const MSG& msg) {
	if (msg.message != WM_TIMER || msg.hwnd || !g_hudLayerRenderRetryTimerId
		|| msg.wParam != g_hudLayerRenderRetryTimerId)
		return false;
	HudLayerCancelRenderRetry();
	return true;
}
