#include "hud/ammo/skeeto_overlay_ui.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "hud/ammo/skeeto_overlay_frame.h"
#include "hud/ammo/skeeto_overlay_render.h"
#include "hud/ammo/skeeto_overlay_window.h"
#include "view/skeeto_xhair_window.h"

#include <mutex>

static constexpr UINT WM_OVERLAY_SYNC = WM_APP + 21;
// Start and join own the handle. Message producers only read the published ID.
static std::mutex g_overlayUiLifecycle;
static HANDLE g_overlayUiThread = nullptr;
static std::atomic<DWORD> g_overlayUiTid{0};
static HANDLE g_overlayUiReady = nullptr;
static std::atomic_bool g_overlayUiRun{ false };
static std::atomic_bool g_hudLayerCanDraw{ false };
static volatile LONG g_hudLayerSyncPending = 0;
static std::atomic<DWORD> g_overlayUiShutdownWait{WAIT_OBJECT_0};

static void OverlayUiDisableIme() {
	HMODULE imm = GetModuleHandleW(L"imm32.dll");
	if (!imm)
		imm = LoadLibraryW(L"imm32.dll");
	if (!imm)
		return;
	using Fn = BOOL(WINAPI*)(DWORD);
	auto fn = (Fn)GetProcAddress(imm, "ImmDisableIME");
	if (fn)
		fn(0);
}

void OverlayUiDestroyHud() {
	HudLayerDestroyPresentation();
	HudLayerMarkUiInactive();
}

static DWORD WINAPI OverlayUiThread(void* readyEvent) {
	MSG boot{};
	PeekMessageW(&boot, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
	OverlayUiDisableIme();
	XhairGdiplusInit();
	g_hudLayerCanDraw.store(XhairGdiplusReady(), std::memory_order_release);
	if (readyEvent)
		SetEvent(readyEvent);
	Log("xhair ui thread start tid=%lu", GetCurrentThreadId());
	OverlayUiApplyHostState();
	MSG msg{};
	while (ClientUiNextMessage(&msg, g_overlayUiRun)) {
		if (HudLayerConsumeRenderRetry(msg)) {
			if (XhairGdiplusReady()) {
				g_hudLayerCanDraw.store(true, std::memory_order_release);
				OverlayUiApplyHostState();
			}
			continue;
		}
		if (msg.message == WM_OVERLAY_SYNC) {
			InterlockedExchange(&g_hudLayerSyncPending, 0);
			OverlayUiApplyHostState();
			continue;
		}
		DispatchMessageW(&msg);
	}
	HudLayerCancelRenderRetry();
	XhairWindowFinish();
	OverlayUiDestroyHud();
	HudLayerReleaseFont();
	g_hudLayerCanDraw.store(false, std::memory_order_release);
	XhairGdiplusShutdown();
	Log("xhair ui thread exit");
	return 0;
}

void OverlayUiPostSync() {
	const DWORD tid = g_overlayUiTid.load(std::memory_order_acquire);
	if (tid)
		PostThreadMessageW(tid, WM_OVERLAY_SYNC, 0, 0);
}

void OverlayUiPostHudSync() {
	const DWORD tid = g_overlayUiTid.load(std::memory_order_acquire);
	if (!tid || InterlockedCompareExchange(&g_hudLayerSyncPending, 1, 0) != 0) return;
	if (!PostThreadMessageW(tid, WM_OVERLAY_SYNC, 0, 0))
		InterlockedExchange(&g_hudLayerSyncPending, 0);
}

static bool OverlayUiStartInternal(HANDLE* readyEvent) {
	if (!g_run.load(std::memory_order_acquire) || !g_clientUiStopEvent) return false;
	const std::lock_guard<std::mutex> lock(g_overlayUiLifecycle);
	if (!g_run.load(std::memory_order_acquire)) return false;
	if (g_overlayUiThread) {
		if (readyEvent) *readyEvent = g_overlayUiReady;
		return g_overlayUiRun.load(std::memory_order_relaxed);
	}
	g_overlayUiRun.store(true, std::memory_order_relaxed);
	if (!g_overlayUiReady)
		g_overlayUiReady = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (g_overlayUiReady)
		ResetEvent(g_overlayUiReady);
	DWORD tid = 0;
	g_overlayUiThread = CreateThread(nullptr, 0, OverlayUiThread, g_overlayUiReady, 0, &tid);
	if (!g_overlayUiThread) {
		g_overlayUiRun.store(false, std::memory_order_relaxed);
		Log("xhair ERROR: ui thread create failed err=%lu", GetLastError());
		return false;
	}
	g_overlayUiTid.store(tid, std::memory_order_release);
	if (readyEvent) *readyEvent = g_overlayUiReady;
	return true;
}

bool OverlayUiStart() {
	return OverlayUiStartInternal(nullptr);
}

bool OverlayUiStartAndWait() {
	HANDLE readyEvent = nullptr;
	if (!OverlayUiStartInternal(&readyEvent)) return false;
	if (readyEvent)
		WaitForSingleObject(readyEvent, 2000);
	return true;
}

bool OverlayUiHasThread() {
	return g_overlayUiTid.load(std::memory_order_acquire) != 0;
}

bool OverlayUiRunning() {
	return g_overlayUiRun.load(std::memory_order_relaxed);
}

bool OverlayUiCanDraw() {
	return g_hudLayerCanDraw.load(std::memory_order_acquire);
}

DWORD OverlayUiLastShutdownWait() {
	return g_overlayUiShutdownWait.load();
}

void OverlayUiPresentHud(const HudLayerSnapshot& frame, HWND& gameWindow, HWND (*findGameWindow)(),
	const std::atomic_bool& wantShown) {
	HudLayerPresent(frame, gameWindow, findGameWindow, wantShown, g_hudLayerCanDraw);
}

void OverlayUiShutdown() {
	const std::lock_guard<std::mutex> lock(g_overlayUiLifecycle);
	g_overlayUiRun.store(false, std::memory_order_relaxed);
	const DWORD tid = g_overlayUiTid.load(std::memory_order_relaxed);
	if (tid)
		PostThreadMessageW(tid, WM_QUIT, 0, 0);
	if (g_overlayUiThread) {
		g_overlayUiShutdownWait = WaitForSingleObject(g_overlayUiThread, 1000);
		if (g_overlayUiShutdownWait != WAIT_OBJECT_0) {
			Log("xhair shutdown: UI owner not finished wait=%lu", g_overlayUiShutdownWait.load());
			return; // The owner still owns its HWND/fonts/GDI+, including on timeout.
		}
		CloseHandle(g_overlayUiThread);
		g_overlayUiThread = nullptr;
	}
	g_overlayUiTid.store(0, std::memory_order_release);
	InterlockedExchange(&g_hudLayerSyncPending, 0);
	XhairWindowResetAfterJoin();
	XhairGdiplusShutdown(); // Also covers Surface-only crosshairs with no UI thread.
	// Windows and drawing resources were released by the UI owner thread.
}
