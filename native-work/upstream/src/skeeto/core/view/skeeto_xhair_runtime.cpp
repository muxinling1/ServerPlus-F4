#include "view/skeeto_xhair_runtime.h"
#include "shared/skeeto_animation_clock.h"
#include "view/skeeto_xhair_runtime_state.h"
#include "bus/skeeto_proxy_bridge.h"
#include "menu/pages/skeeto_overlay_hud_menu.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "clientux/combat/skeeto_stagger_hud.h"
#include "hud/ammo/skeeto_overlay_ui.h"
#include "hud/ammo/skeeto_overlay_frame.h"
#include "view/skeeto_xhair_window.h"
#include "hud/ammo/skeeto_overlay_window.h"
#include "view/skeeto_xhair_engine.h"
#include "settings/skeeto_hud_gate_settings.h"
#include "view/skeeto_xhair_surface.h"
#include "view/skeeto_xhair_style.h"
#include "view/skeeto_tps_aim.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_client_perf_types.h"
#include <atomic>

static std::atomic_bool g_xhairWantShown{ false };
static std::atomic_bool g_xhairRedraw{ false };
static std::atomic_bool g_xhairBoundaryReset{ false };

static std::atomic_bool g_hudLayerWantShown{ false };
static DWORD g_hudLayerRetryAt = 0; // Paint thread only; failed thread start backoff




static void HudLayerTryStartUiThread(DWORD now) {
	if (g_hudLayerRetryAt && static_cast<LONG>(now - g_hudLayerRetryAt) < 0) return;
	g_hudLayerRetryAt = OverlayUiStart() ? 0 : now + 5000u;
}

bool HudOverlayGetAmmoArcConfig(int* offX, int* offY, int* scalePct, int* side, bool* preview) {
	const bool showPreview = HudMenuPage(kMenuPageOverlayAmmo);
	if (offX) *offX = ClampAdd(g_overlayHudSettings.ammo.offsetX, 0, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	if (offY) *offY = ClampAdd(g_overlayHudSettings.ammo.offsetY, 0, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	if (scalePct) *scalePct = ClampAdd(g_overlayHudSettings.ammo.scale, 0, kOverlayHudAmmoSize.minimum, kOverlayHudAmmoSize.maximum);
	if (side) *side = ClampAdd(g_overlayHudSettings.ammo.side, 0, 0, kOverlayHudSideCount - 1);
	if (preview) *preview = showPreview;
	return (g_overlayHudSettings.ammo.enabled || showPreview)
		&& g_hudLayerWantShown.load(std::memory_order_acquire)
		&& OverlayUiCanDraw();
}

bool HudOverlayGetReloadRingConfig(int* offX, int* offY, int* radius, bool* preview) {
	const bool showPreview = HudMenuPage(kMenuPageOverlayReload);
	if (offX) *offX = ClampAdd(g_overlayHudSettings.reload.offsetX, 0, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	if (offY) *offY = ClampAdd(g_overlayHudSettings.reload.offsetY, 0, -kOverlayHudOffsetLimit, kOverlayHudOffsetLimit);
	if (radius) *radius = ClampAdd(g_overlayHudSettings.reload.size, 0, kOverlayHudRingSize.minimum, kOverlayHudRingSize.maximum);
	if (preview) *preview = showPreview;
	return (g_overlayHudSettings.reload.enabled || showPreview)
		&& g_hudLayerWantShown.load(std::memory_order_acquire)
		&& OverlayUiCanDraw();
}

void ReloadOverlayRefreshXhairSuppress() {
    g_reloadOverlaySuppressXhair = false;
    if (!g_overlayHudSettings.reload.enabled || !g_overlayHudSettings.reload.hideCrosshair || HudCustomHidden() || !SkeetoFeaturesOn()
        || !g_run.load(std::memory_order_relaxed) || !g_paintInGame.load(std::memory_order_relaxed)
        || g_paintLoading.load(std::memory_order_relaxed) || g_paintGameUiVisible.load(std::memory_order_relaxed)
        || g_hudPostMissionQuiet || !OverlayUiCanDraw()
        || IdleSwapDeferEntityHud(false)) return;
    bool reloading = false; float frac = 0.f;
    ReloadProgressSample(&reloading, &frac, nullptr);
    g_reloadOverlaySuppressXhair = reloading;
}

static bool HudLayerCandidate() {
	const bool overlayPreview = g_menuVisible && !g_menuParked && OverlayHudEditPage(g_menuPage);
	return g_overlayHudSettings.AnyEnabled() || overlayPreview;
}

bool HudOverlayFrameActive() {
	return HudLayerCandidate() || HudLayerUiActive(std::memory_order_relaxed);
}

void HudOverlayFireGatePaint() {
    if (!g_overlayHudSettings.fire.HasChannels()) return;
    if (!HudLayerFireRouted() || !g_hudLayerWantShown.load(std::memory_order_acquire)
        || !OverlayUiCanDraw()) return;
    bool reloading = false;
    float frac = 0.f, remain = 0.f;
    const bool preview = HudMenuPage(kMenuPageOverlayFireGate);
    if (IdleSwapDeferEntityHud(preview)) return;
    bool show = ReloadProgressSample(&reloading, &frac, &remain);
    reloading=reloading && g_overlayHudSettings.fire.showReload;if(!g_overlayHudSettings.fire.showFire)remain=0.f;
    show=show && (reloading || remain>.04f);
    if (preview && !show) { show = true; reloading = g_overlayHudSettings.fire.showReload; frac = .62f; remain = g_overlayHudSettings.fire.showFire ? .35f : 0.f; }
    if (!show || (!preview && !reloading && remain <= .04f)) return;
    int sw = 0, sh = 0;
    if (!SurfGetScreenSize(&sw, &sh)) return;
    HudLayerSetFireGate(sw, sh, preview, reloading, frac, remain);
}

void HudOverlayFrameCommit(bool allowVisible) {
	const auto sync = HudLayerPublishFrame(allowVisible, g_hudLayerWantShown);
	if (!sync) return;
	const DWORD now = sync->tick;
	if (sync->show && !OverlayUiHasThread())
		HudLayerTryStartUiThread(now);
	OverlayUiPostHudSync();
}


static void XhairSyncEngineHud(bool wantRing, bool wantCustom, bool suite = false) {
	if (!g_run.load(std::memory_order_relaxed) || !g_engine)
		return;
	if (g_paintTid && GetCurrentThreadId() != g_paintTid)
		return;
	CrashMark(5); // kBcXhair
	XhairEngineSync(g_engine, wantRing, wantCustom, suite);
}

static bool XhairPushLayer(bool force) {
	if (!XhairWindowHandle() || !XhairGdiplusReady()) return false;
	g_gameHwnd = FindGameWindow();
	if (!g_gameHwnd) return false;
	RECT crc{};
	if (!GetClientRect(g_gameHwnd, &crc)) return false;
	const int cw = crc.right - crc.left;
	const int ch = crc.bottom - crc.top;
	if (cw < 80 || ch < 80) return false;

	const int win = XhairWantWin();
	int x = (cw - win) / 2;
	int y = (ch - win) / 2;
	POINT pt{ x, y };
	ClientToScreen(g_gameHwnd, &pt);
	return XhairWindowPresent(win, pt, XhairStyleSig(), force, XhairDrawAll);
}

static void HudLayerUiApply() {
	if (!OverlayUiRunning()) return;
	const HudLayerSnapshot frame = HudLayerReadFrame();
	if (!frame.HasRoutes()) {
		OverlayUiDestroyHud();
		return;
	}
	OverlayUiPresentHud(frame, g_gameHwnd, FindGameWindow, g_hudLayerWantShown);
}

static void XhairUiApplyCrosshair() {
	if (!g_xhairSettings.enabled) {
		XhairUiDestroyWindow("overlay off");
		return;
	}

	HWND fg = GetForegroundWindow();
	const HWND xhairWindow = XhairWindowHandle();
	if (xhairWindow && fg == xhairWindow) {
		static DWORD s_lastSteal = 0;
		const DWORD now = GetTickCount();
		if (now - s_lastSteal > 400) {
			s_lastSteal = now;
			Log("xhair stole focus hwnd=%p game=%p — hiding",
				(void*)xhairWindow, (void*)g_gameHwnd);
			XhairLogFocus("stole");
		}
		// NOACTIVATE normally makes this impossible.  If a driver/window-manager
		// edge still promotes us, drop the HWND instead of carrying a suspicious
		// topmost window into the next frame.
		XhairUiDestroyWindow("unexpected foreground");
		g_xhairRedraw.store(true, std::memory_order_release);
		return;
	}

	const bool want = g_xhairWantShown.load(std::memory_order_relaxed);
	if (!want) {
		XhairUiHide();
		return;
	}
	const bool force = g_xhairRedraw.exchange(false, std::memory_order_acq_rel);

	XhairEnsureWindow(XhairWantWin, FindGameWindow);
	if (!XhairPushLayer(force))
		return;
	XhairWindowShow();
}

void OverlayUiApplyHostState() {
	if (!g_run.load(std::memory_order_acquire) || !OverlayUiRunning()) return;
	if (g_xhairBoundaryReset.exchange(false, std::memory_order_acq_rel)) {
		XhairUiDestroyWindow("map boundary");
		OverlayUiDestroyHud();
		g_xhairRedraw.store(true, std::memory_order_release);
	}
	XhairUiApplyCrosshair();
	HudLayerUiApply();
}

void XhairResetWindowOnBoundary() {
	// Boundary callbacks may run outside Paint and the overlay thread.  Publish
	// atomics and wake the owner thread; only that thread calls DestroyWindow.
	g_xhairWantShown.store(false, std::memory_order_release);
	g_hudLayerWantShown.store(false, std::memory_order_release);
	HudLayerClearPublishedFrame();
	g_xhairBoundaryReset.store(true, std::memory_order_release);
	g_xhairRedraw.store(true, std::memory_order_release);
	// Paint can stop during a map transition. Do not leave the old topmost HWND
	// alive until the next Paint; XhairTick remains the fallback if posting fails.
	OverlayUiPostSync();
}

void XhairNotifyChanged() {
	XhairSurfaceInvalidate();
	g_xhairRedraw.store(true, std::memory_order_relaxed);
	OverlayUiPostSync();
}

void XhairHideNow() {
	g_xhairHideScene.store(true, std::memory_order_relaxed);
	XhairResetWindowOnBoundary();
	const DWORD until = GetTickCount() + 2800;
	if (until > g_xhairHideUntil)
		g_xhairHideUntil = until;
}

static void XhairKeepHiddenWhileLoading() {
	g_xhairHideScene.store(true, std::memory_order_relaxed);
	const DWORD until = GetTickCount() + 500;
	if (until > g_xhairHideUntil)
		g_xhairHideUntil = until;
}

void HudLayerTick() {
	const bool candidate = HudLayerCandidate();
	const bool uiThreadWasRunning = OverlayUiHasThread();
	const bool previouslyRouted = HudLayerUiActive(std::memory_order_acquire);
	bool want = candidate && g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn()
		&& g_paintInGame.load(std::memory_order_relaxed)
		&& !g_paintLoading.load(std::memory_order_relaxed)
		&& !g_paintGameUiVisible.load(std::memory_order_relaxed)
		&& !g_hudPostMissionQuiet && !HudCustomHidden();
	if (want) {
		if (!g_gameHwnd || !IsWindow(g_gameHwnd)) g_gameHwnd = FindGameWindow();
		want = g_gameHwnd && GetForegroundWindow() == g_gameHwnd;
	}
	const bool changed = g_hudLayerWantShown.exchange(want, std::memory_order_acq_rel) != want;
	static RECT s_lastWr{};
	static bool s_haveWr = false;
	bool moved = false;
	if (candidate && want && uiThreadWasRunning && OverlayUiHasThread()) {
		RECT wr{};
		if (GetWindowRect(g_gameHwnd, &wr)) {
			moved = !s_haveWr || wr.left != s_lastWr.left || wr.top != s_lastWr.top
				|| wr.right != s_lastWr.right || wr.bottom != s_lastWr.bottom;
			s_lastWr = wr;
			s_haveWr = true;
		}
	} else if (!want) s_haveWr = false;
	if (want && !OverlayUiHasThread())
		HudLayerTryStartUiThread(GetTickCount());
	// A newly enabled overlay publishes its first complete frame at the end of
	// this Paint. Do not wake the UI thread early with the previous empty frame.
	if (((changed && (!want || previouslyRouted)) || moved) && OverlayUiHasThread())
		OverlayUiPostHudSync();
}


// Reach / helping-hand viewmodel anim -> optional Skeeto crosshair suppress (name based).
// Evidence (skeeto.log 2026-09-25): VM m_nSequence only ever read 0/1/2 (= look_poses /
// idle_raw / idle); visible reach uses m_nLayerSequence / m_flLayerStartTime.
// Scope: engine auto reach only (ACT_VM_ITEMPICKUP_* / ACT_VM_HELPINGHAND_*).
// Necola/L4N active inspect abandoned — InspectInitiative plays via SendViewModelAnim /
// SendWeaponAnim(FIDGET/custom INSPECT) with no shared flag; studio act/label/ID often stay idle.
//   C_BaseAnimating::m_pStudioHdr offset = imm32 at GetSequenceActivity+0x18;
//   CStudioHdr {studiohdr_t* +0, virtualmodel_t* +4}; seqdesc stride 0xD4.
// Cached per (studiohdr, checksum, seq). Option OFF => no VM read. Paint thread only.
static bool g_reachResolveTried = false;
static int g_reachHdrOff = -1;
static const uint8_t* (__thiscall* g_reachSeqdescFn)(void*, int) = nullptr;
static int g_offVmLayerSeq = -1;
static int g_offVmLayerStart = -1;
static int g_reachLastMainSeq = -2;
static int g_reachLastLayerSeq = -2;
static int g_reachLastHit = -1;
static int g_reachLastLayerKey = 0;
static DWORD g_reachLayerChangeTick = 0;
static DWORD g_reachMainChangeTick = 0;

struct ReachSeqInfo {
	const void* studio;
	int checksum;
	int seq;
	int phase; // 0 none, 1 extend, 2 loop, 3 retract, 4 other reach
	float dur;
	char act[48];
	char label[48];
};
static constexpr int kReachCacheCap = 48;
static ReachSeqInfo g_reachCache[kReachCacheCap];
static int g_reachCacheN = 0;
static int g_reachCacheNext = 0;

static void ReachCopyName(char* dst, int cap, const char* src) {
	if (!dst || cap <= 0) return;
	dst[0] = 0;
	if (!src || !PtrCommitted(src)) return;
	__try {
		int i = 0;
		for (; i < cap - 1 && src[i]; ++i) {
			const char c = src[i];
			dst[i] = (c >= 32 && c < 127) ? c : '?';
		}
		dst[i] = 0;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		dst[0] = 0;
	}
}

static int ReachAnimPhaseFromAct(const char* act) {
	if (!act || !act[0]) return 0;
	if (_strnicmp(act, "ACT_VM_ITEMPICKUP", 17) != 0 && _strnicmp(act, "ACT_VM_HELPINGHAND", 18) != 0)
		return 0;
	char up[48];
	int i = 0;
	for (; i < 47 && act[i]; ++i) up[i] = (act[i] >= 'a' && act[i] <= 'z') ? (char)(act[i] - 32) : act[i];
	up[i] = 0;
	if (strstr(up, "_EXTEND")) return 1;
	if (strstr(up, "_LOOP")) return 2;
	if (strstr(up, "_RETRACT")) return 3;
	return 4;
}

// Label backup for retail/mod seqs that keep a useful name but odd act string.
static int ReachAnimPhaseFromLabel(const char* label) {
	if (!label || !label[0]) return 0;
	char up[48];
	int i = 0;
	for (; i < 47 && label[i]; ++i) up[i] = (label[i] >= 'a' && label[i] <= 'z') ? (char)(label[i] - 32) : label[i];
	up[i] = 0;
	if (strstr(up, "ITEMPICKUP") || strstr(up, "ITEM_PICKUP") || strstr(up, "ITEM PICKUP")) return 4;
	if (strstr(up, "HELPINGHAND") || strstr(up, "HELPING_HAND") || strstr(up, "HELPING HAND")) return 4;
	return 0;
}

// Engine auto-reach activity IDs (Necola const.h enum order, ACT_RESET=0).
static int ReachAnimPhaseFromActId(int act) {
	if (act >= 820 && act <= 939) {
		const int r = (act - 820) % 6;
		if (r <= 1) return 1;
		if (r <= 3) return 2;
		return 3;
	}
	if (act >= 1284 && act <= 1295) {
		const int r = (act - 1284) % 6;
		if (r <= 1) return 1;
		if (r <= 3) return 2;
		return 3;
	}
	return 0;
}

static int ReachAnimActivityOf(void* animating, int seq) {
	if (!g_staggerActivityFn || !animating || seq < 0 || seq > 4096) return 0;
	int activity = 0;
	__try {
		activity = g_staggerActivityFn(animating, seq);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_staggerActivityFn = nullptr;
		return 0;
	}
	return activity;
}

int SktAnimatingStudioHdrOff() {
	static int off = -2;
	if (off != -2) return off;
	off = -1;
	StaggerHudResolveActivityFn();
	const uint8_t* f = (const uint8_t*)g_staggerActivityFn;
	if (f && PtrCommitted(f) && PtrCommitted(f + 0x1E)) {
		// 83 BE imm32 00 : cmp dword ptr [esi+m_pStudioHdr], 0
		unsigned char op[7]{};
		if (skmem::Copy(op, f + 0x18, sizeof(op)) && op[0] == 0x83 && op[1] == 0xBE && op[6] == 0x00) {
			const int v = *(const int*)(op + 2);
			if (v >= 0x100 && v <= 0x3000) off = v;
		}
	}
	return off;
}

static void ReachAnimResolve() {
	if (g_reachResolveTried) return;
	g_reachResolveTried = true;
	g_reachHdrOff = SktAnimatingStudioHdrOff();
	const uint8_t* f = (const uint8_t*)g_staggerActivityFn;
	if (f && PtrCommitted(f) && PtrCommitted(f + 0x50)) {
		if (f[0x4A] == 0xE8) {
			const uint8_t* gsa = f + 0x4F + *(const int32_t*)(f + 0x4B);
			static const uint8_t kGsa[] = { 0x55, 0x8B, 0xEC, 0x57, 0x8B, 0x7D, 0x08, 0x85, 0xFF, 0x74 };
			if (IsExec((void*)gsa) && PtrCommitted(gsa + 0x32) && !memcmp(gsa, kGsa, sizeof(kGsa)) && gsa[0x2D] == 0xE8) {
				const uint8_t* sd = gsa + 0x32 + *(const int32_t*)(gsa + 0x2E);
				static const uint8_t kSd[] = { 0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x56, 0x8B, 0xF1, 0x85, 0xC0, 0x78 };
				if (IsExec((void*)sd) && PtrCommitted(sd + 12) && !memcmp(sd, kSd, sizeof(kSd)))
					g_reachSeqdescFn = (const uint8_t* (__thiscall*)(void*, int))sd;
			}
		}
	}
	void* bc = GetIface("client.dll", "VClient016");
	if (bc) {
		using Fn = ClientClass*(__thiscall*)(void*);
		auto getCc = (Fn)VGet(bc, 7);
		if (getCc && IsExec((void*)getCc)) {
			for (ClientClass* cc = getCc(bc); cc; cc = cc->next) {
				if (!cc->name || !cc->table) continue;
				if (strcmp(cc->name, "CTerrorViewModel") != 0 && strcmp(cc->name, "CBaseViewModel") != 0) continue;
				const int ls = FindOffset(cc->table, "m_nLayerSequence");
				const int lt = FindOffset(cc->table, "m_flLayerStartTime");
				if (ls > 0 && ls <= 0x3FF0 && lt > 0 && lt <= 0x3FF0) {
					g_offVmLayerSeq = ls;
					g_offVmLayerStart = lt;
					break;
				}
			}
		}
	}
	if (DebugLogWanted())
		Log("[ReachAnim]: resolve hdrOff=0x%X seqdescFn=%p layerSeqOff=%d layerStartOff=%d",
			g_reachHdrOff, (void*)g_reachSeqdescFn, g_offVmLayerSeq, g_offVmLayerStart);
}

static bool ReachAnimFillSeqInfo(void* hdrObj, const uint8_t* studio, void* vmodel, int seq, ReachSeqInfo* info) {
	__try {
		const uint8_t* sd = nullptr;
		if (!vmodel) {
			const int n = *(const int*)(studio + 0xBC);
			if (n <= 0 || n > 4096 || seq >= n) return false;
			sd = studio + *(const int*)(studio + 0xC0) + seq * 0xD4;
		} else {
			if (!g_reachSeqdescFn || !PtrCommitted((const uint8_t*)vmodel + 0x18)) return false;
			const int n = *(const int*)((const uint8_t*)vmodel + 0x14);
			if (n <= 0 || n > 8192 || seq >= n) return false;
			sd = g_reachSeqdescFn(hdrObj, seq);
		}
		if (!sd || !PtrCommitted(sd) || !PtrCommitted(sd + 0xD4)) return false;
		const int basep = *(const int*)sd;
		const uint8_t* group = sd + basep;
		if (basep >= 0 || !PtrCommitted(group) || !PtrCommitted(group + 0xC4)
			|| *(const int*)group != 0x54534449) return false;
		ReachCopyName(info->label, (int)sizeof(info->label), (const char*)(sd + *(const int*)(sd + 4)));
		ReachCopyName(info->act, (int)sizeof(info->act), (const char*)(sd + *(const int*)(sd + 8)));
		const int nAnim = *(const int*)(group + 180);
		const int animIdx = *(const int*)(group + 184);
		const short* a0p = (const short*)(sd + *(const int*)(sd + 60));
		if (PtrCommitted(a0p)) {
			const int a0 = *a0p;
			if (a0 >= 0 && a0 < nAnim) {
				const uint8_t* ad = group + animIdx + a0 * 100;
				if (PtrCommitted(ad) && PtrCommitted(ad + 20)) {
					const float fps = *(const float*)(ad + 8);
					const int nf = *(const int*)(ad + 16);
					if (fps > 0.1f && fps < 1000.f && nf > 1 && nf < 10000)
						info->dur = (float)(nf - 1) / fps;
				}
			}
		}
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
	info->phase = ReachAnimPhaseFromAct(info->act);
	if (!info->phase)
		info->phase = ReachAnimPhaseFromLabel(info->label);
	return true;
}

// Copies the classification into *out (cache slots may be recycled by the next lookup).
static bool ReachAnimSeqInfo(void* vm, int seq, ReachSeqInfo* out) {
	if (!vm || !out || seq < 0 || seq > 4096 || g_reachHdrOff < 0) return false;
	void* const* hp = (void* const*)((const uint8_t*)vm + g_reachHdrOff);
	if (!PtrCommitted(hp)) return false;
	uint8_t* hdrObj = (uint8_t*)*hp;
	if (!hdrObj || !PtrCommitted(hdrObj) || !PtrCommitted(hdrObj + 8)) return false;
	const uint8_t* studio = *(const uint8_t* const*)hdrObj;
	void* vmodel = *(void* const*)(hdrObj + 4);
	if (!studio || !PtrCommitted(studio) || !PtrCommitted(studio + 0x158)) return false;
	if (*(const int*)studio != 0x54534449) return false; // "IDST"
	const int ver = *(const int*)(studio + 4);
	if (ver < 44 || ver > 49) return false;
	const int checksum = *(const int*)(studio + 8);
	for (int i = 0; i < g_reachCacheN; ++i) {
		const ReachSeqInfo& c = g_reachCache[i];
		if (c.studio == studio && c.checksum == checksum && c.seq == seq) {
			*out = c;
			return true;
		}
	}
	ReachSeqInfo info{};
	info.studio = studio;
	info.checksum = checksum;
	info.seq = seq;
	ReachAnimFillSeqInfo(hdrObj, studio, vmodel, seq, &info); // failures cache as phase 0
	// Auto-reach backup when seqdesc act string is empty/odd.
	if (!info.phase) {
		const int actId = ReachAnimActivityOf(vm, seq);
		info.phase = ReachAnimPhaseFromActId(actId);
		if (info.phase && !info.act[0] && actId > 0)
			snprintf(info.act, sizeof(info.act), "id:%d", actId);
	}
	const int slot = g_reachCacheN < kReachCacheCap ? g_reachCacheN++ : g_reachCacheNext;
	if (g_reachCacheN >= kReachCacheCap) g_reachCacheNext = (slot + 1) % kReachCacheCap;
	g_reachCache[slot] = info;
	*out = info;
	return true;
}

bool SkeetoXhairSuppressed() {
	return g_reachAnimSuppress || g_reloadOverlaySuppressXhair;
}

void ReachAnimRefreshSuppress() {
	g_reachAnimSuppress = false;
	if (!g_xhairSettings.hideOnReach) {
		g_reachAnimHoldUntil = 0;
		g_reachLastMainSeq = -2;
		g_reachLastLayerSeq = -2;
		g_reachLastHit = -1;
		return;
	}
	if (g_paintTid && GetCurrentThreadId() != g_paintTid)
		return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn())
		return;
	if (!g_engine || !EngInGame())
		return;
	const DWORD now = SkeetoAnimationMs();
	const bool holding = g_reachAnimHoldUntil != 0 && (LONG)(g_reachAnimHoldUntil - now) > 0;

	ReachAnimResolve();
	bool hit = false;
	ReachSeqInfo mi{}, li{};
	int mainSeq = -1, layerSeq = -1;
	float layerStart = 0.f, cur = 0.f, el = -1.f;
	do {
		if (g_reachHdrOff < 0) break;
		if (g_offViewModel < 0 || g_offViewModel > 0x4000) break;
		const int local = EngLocal();
		if (local <= 0 || local >= 64) break;
		void* me = EntGet(local);
		if (!me || !EntReadable(me)) break;
		if (g_offTeam >= 0 && g_offTeam <= 0x4000) {
			const int* team = (const int*)((const uint8_t*)me + g_offTeam);
			if (!PtrCommitted(team) || *team != 2) break;
		}
		if (g_offLifeState >= 0 && g_offLifeState <= 0x4000) {
			const uint8_t* life = (const uint8_t*)me + g_offLifeState;
			if (!PtrCommitted(life) || *life != 0) break;
		}
		if (g_offObserverMode >= 0 && g_offObserverMode <= 0x4000) {
			const int* obs = (const int*)((const uint8_t*)me + g_offObserverMode);
			if (PtrCommitted(obs) && *obs != 0) break;
		}
		const int* ph = (const int*)((const uint8_t*)me + g_offViewModel);
		if (!PtrCommitted(ph)) break;
		const int vmIdx = EntIndexFromHandle(*ph);
		if (vmIdx <= 0 || vmIdx >= 2048) break;
		void* vm = EntGet(vmIdx);
		if (!vm || !EntReadable(vm)) break;

		if (g_offAnimSequence >= 0 && g_offAnimSequence <= 0x3FF0) {
			const int* p = (const int*)((const uint8_t*)vm + g_offAnimSequence);
			if (PtrCommitted(p)) mainSeq = *p;
		}
		if (g_offVmLayerSeq > 0 && g_offVmLayerStart > 0) {
			const int* ps = (const int*)((const uint8_t*)vm + g_offVmLayerSeq);
			const float* pt = (const float*)((const uint8_t*)vm + g_offVmLayerStart);
			if (PtrCommitted(ps) && PtrCommitted(pt)) {
				layerSeq = *ps;
				layerStart = *pt;
				if (!(layerStart == layerStart)) layerStart = 0.f;
			}
		}
		if (mainSeq >= 0 && ReachAnimSeqInfo(vm, mainSeq, &mi) && mi.phase) {
			float cycle = 0.f;
			if (g_offAnimCycle >= 0 && g_offAnimCycle <= 0x3FF0) {
				const float* pc = (const float*)((const uint8_t*)vm + g_offAnimCycle);
				if (PtrCommitted(pc)) cycle = *pc;
			}
			if (mainSeq != g_reachLastMainSeq) g_reachMainChangeTick = now;
			const bool loopFresh = (LONG)(now - g_reachMainChangeTick) < 30000; // same 30 s cap as the layer loop
			if ((mi.phase == 2 && loopFresh) || (cycle == cycle && cycle >= 0.f && cycle < 0.98f)) hit = true;
		}
		if (layerSeq >= 0 && ReachAnimSeqInfo(vm, layerSeq, &li) && li.phase) {
			const int key = layerSeq * 131071 + (int)(layerStart * 20.f);
			if (key != g_reachLastLayerKey) {
				g_reachLastLayerKey = key;
				g_reachLayerChangeTick = now;
			}
			cur = EngClientCurTime();
			if (cur > 0.f && layerStart > 0.f && cur - layerStart > -1.f && cur - layerStart < 120.f)
				el = cur - layerStart;
			else
				el = (float)(now - g_reachLayerChangeTick) / 1000.f;
			const float dur = li.dur > 0.05f ? li.dur : 1.0f;
			if (li.phase == 2) {
				if (el < 30.f) hit = true; // loop layer: held while it stays the layer; 30 s safety cap
			} else if (el < dur + 0.05f) {
				hit = true;
			}
		}
	} while (0);

	if (DebugLogWanted() && g_reachLogLeft > 0
		&& (mainSeq != g_reachLastMainSeq || layerSeq != g_reachLastLayerSeq || (int)hit != g_reachLastHit)) {
		--g_reachLogLeft;
		Log("[ReachAnim]: main seq=%d act=%s label=%s ph=%d | layer seq=%d act=%s label=%s ph=%d start=%.2f cur=%.2f el=%.2f dur=%.2f | hit=%d",
			mainSeq, mi.act[0] ? mi.act : "-", mi.label[0] ? mi.label : "-", mi.phase,
			layerSeq, li.act[0] ? li.act : "-", li.label[0] ? li.label : "-", li.phase,
			layerStart, cur, el, li.dur, hit ? 1 : 0);
	}
	g_reachLastMainSeq = mainSeq;
	g_reachLastLayerSeq = layerSeq;
	g_reachLastHit = hit ? 1 : 0;

	if (hit) {
		g_reachAnimSuppress = true;
		g_reachAnimHoldUntil = now + 100;
	} else if (holding) {
		g_reachAnimSuppress = true;
	} else {
		g_reachAnimHoldUntil = 0;
	}
}

void XhairTick() {
	if (!g_run.load(std::memory_order_relaxed)) return;
	// fable5/1.4.6: XhairTick may ClientCmd/cvar — Paint thread only after hook is up.
	if (g_paintTid && GetCurrentThreadId() != g_paintTid)
		return;
	if (g_xhairBoundaryReset.load(std::memory_order_acquire))
		OverlayUiPostSync();
	ReachAnimRefreshSuppress();
	const bool reachHidesXhair = SkeetoXhairSuppressed();
	// Suite reticle stays on from its own switch. Other Skeeto crosshairs keep
	// their own Wanted paths and must not demote or be demoted by the suite.
	const bool explicitStyle = g_xhairSettings.enabled || g_xhairSettings.ringEnabled || g_xhairSettings.textureEnabled;
	const bool suite = SignalEnabled(SigReticle);
	static bool s_allOffPosted = false;
	if (g_xhairSettings.hideAll || (!suite && !explicitStyle && !g_xhairSettings.thirdPersonEnabled && !g_optClientTpsAim)) {
		g_xhairWantShown.store(false, std::memory_order_relaxed);
		if (OverlayUiHasThread() && !s_allOffPosted) {
			s_allOffPosted = true;
			OverlayUiPostSync();
		}
		// Restore once if any Skeeto crosshair previously owned engine Cvars. A
		// never-enabled, fully disabled crosshair does not touch Cvars here.
		if (XhairEngineHasOverride())
			XhairSyncEngineHud(false, false);
		else
			XhairEngineNoteDisabled();
		return;
	}
	s_allOffPosted = false;
	if (!g_gameHwnd || !IsWindow(g_gameHwnd))
		g_gameHwnd = FindGameWindow();
	static bool s_noWndPosted = false;
	if (!g_gameHwnd) {
		if (XhairSuiteActive()) XhairSyncEngineHud(false, false);
		g_xhairWantShown.store(false, std::memory_order_relaxed);
		if (OverlayUiHasThread() && !s_noWndPosted) {
			s_noWndPosted = true;
			OverlayUiPostSync();
		}
		return;
	}
	s_noWndPosted = false;
	const bool paintOwns = g_paintTid && GetCurrentThreadId() == g_paintTid;
	const bool loading = paintOwns
		? g_paintLoading.load(std::memory_order_relaxed)
		: (g_engine && EngDrawingLoading());
	const DWORD now = GetTickCount();
	if (loading) {
		XhairKeepHiddenWhileLoading();
	} else if (g_xhairHideUntil && now < g_xhairHideUntil) {
		g_xhairHideScene.store(true, std::memory_order_relaxed);
	} else {
		g_xhairHideUntil = 0;
		g_xhairHideScene.store(false, std::memory_order_relaxed);
	}
	const bool ingame = paintOwns
		? g_paintInGame.load(std::memory_order_relaxed)
		: (g_engine && EngInGame());
	const bool feat = SkeetoFeaturesOn();
	const bool hideScene = g_xhairHideScene.load(std::memory_order_relaxed);
	const bool transitionQuiet = g_hudTransitionQuiet.load(std::memory_order_relaxed);
	const bool gameUiVisible = g_paintGameUiVisible.load(std::memory_order_relaxed);
	const bool localAlive = g_dbgLifeState.load(std::memory_order_relaxed) == 0
		&& g_dbgLocalTeam.load(std::memory_order_relaxed) == 2
		&& g_dbgObsMode.load(std::memory_order_relaxed) == 0;
	const bool thirdFix = g_xhairSettings.thirdPersonEnabled && XhairThirdPersonActive();
	const bool tpsCenter=TpsAimCenterOverlayActive();
	const bool centerVisible = feat && ingame && !hideScene && !loading && !transitionQuiet
		&& !gameUiVisible && localAlive && !thirdFix && !tpsCenter && !reachHidesXhair;
	const bool wantSuite = suite && centerVisible && SignalHudReplacingWeapon();
	const bool wantOverlay = g_xhairSettings.enabled && centerVisible;
	const bool wantRing = feat && g_xhairSettings.ringEnabled && ingame && !hideScene && !loading
		&& !transitionQuiet && !gameUiVisible && !thirdFix
		&& !reachHidesXhair;
	// The dynamic ring owns the stock crosshair continuously. The third-person marker owns it only
	// while third person is active; first person restores the user's normal crosshair state.
	const bool wantCustom = feat && ingame && !hideScene && !loading
		&& !transitionQuiet && !gameUiVisible && (g_xhairSettings.ringEnabled || thirdFix || tpsCenter)
		&& !reachHidesXhair;

	HWND fg = GetForegroundWindow();
	const HWND xhairWindow = XhairWindowHandle();
	// Do not SetForegroundWindow(Valve001) from a worker.
	if (xhairWindow && fg == xhairWindow)
		g_xhairWantShown.store(false, std::memory_order_relaxed);
	const bool gameFg = (fg && fg == g_gameHwnd);
	static DWORD s_otherSince = 0;
	if (!gameFg && fg != xhairWindow) {
		if (!s_otherSince) s_otherSince = now;
	} else {
		s_otherSince = 0;
	}
	const bool lingerOther = s_otherSince && (now - s_otherSince >= 500);
	const bool wantShown = wantOverlay && !lingerOther && !(xhairWindow && fg == xhairWindow);
	if (!wantOverlay) {
		g_xhairWantShown.store(false, std::memory_order_relaxed);
		XhairWindowSetParked(false);
	} else if (lingerOther) {
		g_xhairWantShown.store(false, std::memory_order_relaxed);
		if (!XhairWindowParked()) {
			XhairWindowSetParked(true);
			Log("xhair parked (other app focused)");
			XhairLogFocus("park");
		}
	} else {
		if (XhairWindowParked()) {
			XhairWindowSetParked(false);
			Log("xhair unparked");
			XhairLogFocus("unpark");
		}
		g_xhairWantShown.store(true, std::memory_order_relaxed);
	}

	if (g_xhairSettings.enabled || OverlayUiHasThread()) {
		static bool s_postedWant = false;
		static bool s_postedPark = false;
		static bool s_postedOpt = false;
		static RECT s_postedWr{};
		static bool s_postedWrOk = false;
		RECT wr{};
		const bool wrOk = GetWindowRect(g_gameHwnd, &wr) != 0;
		const bool moved = wrOk && (!s_postedWrOk
			|| wr.left != s_postedWr.left || wr.top != s_postedWr.top
			|| wr.right != s_postedWr.right || wr.bottom != s_postedWr.bottom);
		const bool force = g_xhairRedraw.load(std::memory_order_relaxed);
		const bool need = force
			|| wantShown != s_postedWant
			|| XhairWindowParked() != s_postedPark
			|| g_xhairSettings.enabled != s_postedOpt
			|| moved
			|| (g_xhairSettings.enabled && !OverlayUiHasThread());
		if (need) {
			s_postedWant = wantShown;
			s_postedPark = XhairWindowParked();
			s_postedOpt = g_xhairSettings.enabled;
			s_postedWr = wr;
			s_postedWrOk = wrOk;
			if (g_xhairSettings.enabled)
				OverlayUiStartAndWait();
			OverlayUiPostSync();
		}
	}
	XhairSyncEngineHud(wantRing, wantCustom, wantSuite);
}

void XhairShutdown() {
	XhairEngineInvalidate();
	g_xhairWantShown.store(false, std::memory_order_relaxed);
	g_hudLayerWantShown.store(false, std::memory_order_release);
	OverlayUiShutdown();
}





// Forward decls — defined later
