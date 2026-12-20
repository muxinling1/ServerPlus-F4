#include "bus/helpers/skeeto_surf_helpers.h"
#include "hud/satellite/skeeto_cache_offload_hud.h"
#include "hud/satellite/skeeto_cache_offload_hud_bus_externs.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "platform/skeeto_cache_offload.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_ui_text.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include <Windows.h>
#include <cstdio>

// Independent screen HUD; default OFF, gated by the master option.
// This HUD never starts a host or installs cache hooks.
bool g_optCacheOffloadHud = false;
int g_cacheHudFont = 16, g_cacheHudScale = 100, g_cacheHudAlign = 1;
bool g_cacheHudAbs = false;
int g_cacheHudOffX = 24, g_cacheHudOffY = 168;
static bool g_cacheHudDirty = true;

void CacheOffloadHudResetSettings() {
	g_optCacheOffloadHud = false;
	g_cacheHudFont = 16;
	g_cacheHudScale = 100;
	g_cacheHudAlign = 1;
	g_cacheHudAbs = false;
	g_cacheHudOffX = 24;
	g_cacheHudOffY = 168;
	CacheOffloadHudInvalidateFont();
}

void ClampCacheOffloadHud() {
	if (g_cacheHudAlign < 0) g_cacheHudAlign = 0;
	if (g_cacheHudAlign > 3) g_cacheHudAlign = 3;
	ClampHudAbsCoord(g_cacheHudAbs, &g_cacheHudOffX, &g_cacheHudOffY, 0, 600);
	HudClampFont(&g_cacheHudFont);
	g_cacheHudScale = HudClampScale(g_cacheHudScale);
}

static constexpr int kCacheHudFitAttempts = 3;


bool CacheOffloadHudWanted() {
	return g_optCacheOffload && HudWantsDraw(g_optCacheOffloadHud, kMenuPageCacheOffload);
}

struct CacheOffloadHudLayout {
	bool valid = false, english = false, demo = false;
	DWORD at = 0;
	int sw = 0, sh = 0, requestedPx = 0, scale = 0;
	int px = 0, pad = 0, rowH = 0, titleH = 0, width = 0, height = 0, tagWidth = 0;
	unsigned long font = 0;
	const wchar_t* title = nullptr;
	const wchar_t* tag = nullptr;
	const wchar_t* labels[7]{};
	wchar_t values[7][112]{};
	int valueWidths[7]{};
	COLORREF accent = RGB(103, 212, 193);
};
static const wchar_t* CacheOffloadHudState(const skeeto_cache::Snapshot& s, bool demo) {
	if (demo) return UiText(UiId::CacheHudDemo, L"示例");
	if (!g_cacheOffloadLaunch) return UiText(UiId::CacheHudRestart, L"待重启");
	if (s.reclaiming) return UiText(UiId::CacheHudReclaiming, L"回收中");
	switch (s.status) {
	case skeeto_cache::Status::Ready: return UiText(UiId::CacheHudRunning, L"运行中");
	case skeeto_cache::Status::Starting: return UiText(UiId::CacheHudWaiting, L"等待接口");
	case skeeto_cache::Status::Unsupported: return UiText(UiId::CacheHudUnsupported, L"版本不符");
	case skeeto_cache::Status::Conflict: return UiText(UiId::CacheHudConflict, L"接口改动");
	case skeeto_cache::Status::HostFailed: return UiText(UiId::CacheHudHostFailed, L"宿主离线");
	default: return UiText(UiId::CacheHudUnavailable, L"未就绪");
	}
}
static void CacheOffloadHudRefresh(CacheOffloadHudLayout& c, int sw, int sh, bool demo, DWORD now) {
	c.valid = false; g_cacheHudDirty = false; c.at = now; c.sw = sw; c.sh = sh; c.demo = demo;
	c.english = g_uiEnglish.load(std::memory_order_relaxed);
	c.scale = HudClampScale(g_cacheHudScale);
	c.requestedPx = HudScalePx(g_cacheHudFont, c.scale);
	c.title = UiText(UiId::CacheOffloadTitle, L"缓存搬运");
	const auto s = skeeto_cache::ReadSnapshot();
	c.tag = CacheOffloadHudState(s, demo);
	c.accent = demo || s.status == skeeto_cache::Status::Ready ? RGB(103, 212, 193) : RGB(245, 183, 79);
	c.labels[0] = UiText(UiId::CacheHudCurrent, L"当前外置");
	c.labels[1] = UiText(UiId::CacheHudPeakMoved, L"峰值 / 累计");
	c.labels[2] = UiText(UiId::CacheHudKinds, L"模型 / 动画 / 声音");
	c.labels[3] = UiText(UiId::CacheHudSourceLocked, L"源缓存 / 锁定采样");
	c.labels[4] = UiText(UiId::CacheHudCounts, L"取回 / 失败 / 保留");
	c.labels[5] = UiText(UiId::CacheHudAvReclaimed, L"AV剩余 / VA释放累计");
	c.labels[6] = UiText(UiId::CacheHudTiming, L"维护均 / 峰 / 取回峰");
	const double mb = 1048576.0;
	swprintf_s(c.values[0], UiText(UiId::CacheHudCurrentValue, L"%.2f MB / %u项"),
		demo ? 24.25 : (s.meshBytes + s.animationBytes + s.audioBytes) / mb, demo ? 68u : s.coldItems);
	swprintf_s(c.values[1], L"%.2f / %.2f MB", demo ? 32.50 : s.peakColdBytes / mb, demo ? 45.25 : s.movedBytes / mb);
	swprintf_s(c.values[2], L"%.2f / %.2f / %.2f MB", demo ? 12.50 : s.meshBytes / mb,
		demo ? 8.25 : s.animationBytes / mb, demo ? 3.50 : s.audioBytes / mb);
	const uint64_t resident = uint64_t(s.residentBytes[0]) + s.residentBytes[1] + s.residentBytes[2];
	const uint64_t locked = uint64_t(s.lockedBytes[0]) + s.lockedBytes[1] + s.lockedBytes[2];
	if (demo || (s.boundMask && s.inventoryReady)) swprintf_s(c.values[3], L"%.1f / %.1f MB", demo ? 192.0 : resident / mb, demo ? 96.0 : locked / mb);
	else if(s.boundMask)swprintf_s(c.values[3], L"%.1f / -- MB",resident/mb);
	else wcscpy_s(c.values[3], L"-- / -- MB");
	swprintf_s(c.values[4], L"%u / %u / %u", demo ? 20u : s.restores, demo ? 0u : s.failures, demo ? 12u : s.unsafeItems);
	MEMORYSTATUSEX memory{}; memory.dwLength = sizeof(memory);
	const bool haveAv = !demo && GlobalMemoryStatusEx(&memory) != FALSE;
	if (demo || haveAv) swprintf_s(c.values[5], L"%.0f / %.2f MB", demo ? 960.0 : memory.ullAvailVirtual / mb, demo ? 24.0 : s.moveReleasedVaBytes / mb);
	else swprintf_s(c.values[5], L"-- / %.2f MB", s.moveReleasedVaBytes / mb);
	if (demo || s.timing) swprintf_s(c.values[6], L"%.3f / %.3f / %.3f ms", demo ? 0.015 : s.maintenanceAvgMs,
		demo ? 0.120 : s.maintenancePeakMs, demo ? 0.180 : s.restorePeakMs);
	else wcscpy_s(c.values[6], L"-- / -- / -- ms");
	// Measure with the actual Surface font. A bounded fallback keeps large font
	// settings on screen without recreating fonts on every Paint.
	c.px = c.requestedPx;
	static SurfOwnedHudFont fitFonts[kCacheHudFitAttempts];
	for (int attempt = 0; attempt < kCacheHudFitAttempts; ++attempt) {
		auto& font = fitFonts[attempt];
		c.font = HudAcquireLayoutFont(c.px, font, 700);
		if (!c.font) return;
		c.pad = HudScalePx(8, c.scale);
		c.rowH = font.linePx + HudScalePx(4, c.scale);
		c.titleH = c.rowH + HudScalePx(6, c.scale);
		int labelW = 0, valueW = SurfTextWFont(c.font, L"1024.00 / 8192.00 MB");
		for (int i = 0; i < 7; ++i) {
			const int lw = SurfTextWFont(c.font, c.labels[i]);
			c.valueWidths[i] = SurfTextWFont(c.font, c.values[i]);
			if (lw > labelW) labelW = lw;
			if (c.valueWidths[i] > valueW) valueW = c.valueWidths[i];
		}
		c.tagWidth = SurfTextWFont(c.font, c.tag);
		c.width = labelW + valueW + c.pad * 3;
		const int titleWidth = SurfTextWFont(c.font, c.title) + c.tagWidth + c.pad * 4;
		if (titleWidth > c.width) c.width = titleWidth;
		c.height = c.pad * 2 + c.titleH + c.rowH * 7;
		const int maxW = sw > 32 ? sw - 32 : sw, maxH = sh > 32 ? sh - 32 : sh;
		if (c.width <= maxW && c.height <= maxH) { c.valid = true; break; }
		if (c.px <= 10) break;
		const float ratioW = float(maxW) / c.width, ratioH = float(maxH) / c.height;
		int next = int(c.px * (ratioW < ratioH ? ratioW : ratioH) * 0.94f);
		if (next >= c.px) next = c.px - 1;
		c.px = next < 10 ? 10 : next;
	}
	g_cacheHudDirty = false;
}
void CacheOffloadHudPaint() {
	if (!CacheOffloadHudWanted() || !g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading() || !MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw <= 0 || sh <= 0) return;
	const bool demo = HudMenuPage(kMenuPageCacheOffload) || HudLayoutPeer(g_optCacheOffloadHud, kMenuPageCacheOffload);
	const DWORD now = GetTickCount();
	static CacheOffloadHudLayout c;
	if (g_cacheHudDirty || !c.at || c.sw != sw || c.sh != sh || c.demo != demo
		|| c.english != g_uiEnglish.load(std::memory_order_relaxed)
		|| c.scale != HudClampScale(g_cacheHudScale) || c.requestedPx != HudScalePx(g_cacheHudFont, c.scale)
		|| now - c.at >= 1000u) CacheOffloadHudRefresh(c, sw, sh, demo, now);
	if (!c.valid) return;
	int x = 0, y = 0;
	HudFinalizePos(&g_cacheHudAbs, &g_cacheHudOffX, &g_cacheHudOffY, g_cacheHudAlign,
		sw, sh, c.width, c.height, &x, &y);
	HudPanelShadow(x, y, c.width, c.height);
	HudGlassBody(x, y, c.width, c.height);
	HudSideAccent(x, y, c.height, c.accent, HudScalePx(3, c.scale));
	SurfTextAt(c.font, x + c.pad, y + c.pad, RGB(184, 222, 232), c.title);
	SurfTextAt(c.font, x + c.width - c.pad - c.tagWidth, y + c.pad, c.accent, c.tag);
	for (int i = 0; i < 7; ++i) {
		const int ty = y + c.pad + c.titleH + c.rowH * i;
		SurfTextAt(c.font, x + c.pad, ty, RGB(180, 196, 201), c.labels[i]);
		SurfTextAt(c.font, x + c.width - c.pad - c.valueWidths[i], ty,
			i == 0 ? RGB(119, 228, 208) : RGB(229, 234, 236), c.values[i]);
	}
}
void CacheOffloadHudInvalidateFont() {
	g_cacheHudDirty = true;
}
