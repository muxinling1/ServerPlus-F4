// Platform Surface / HUD layout helpers (Phase F wave 1 + 2). Decls in skeeto_surf_helpers.h.
#include "bus/helpers/skeeto_surf_helpers.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_memread.h"
#include "platform/skeeto_vgui_panel.h"
#include "platform/skeeto_game_files.h"
#include "shared/skeeto_fcvar_bits.h"
#include "settings/skeeto_elim_hud_settings.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string_view>
#include <tuple>

extern int g_hudResolutionScalePct;
extern bool MenuGdiNow();
extern HDC g_menuPaintDc;
extern DWORD g_menuPaintTid;
extern HFONT g_menuGdiFont;
extern int g_menuGdiFontTall;
extern int g_menuGdiR, g_menuGdiG, g_menuGdiB;
extern unsigned long g_menuFont;
extern int g_menuFontTall;
extern int g_menuFontFlags;
extern int g_uiOutline;
extern int g_elimFont, g_elimLang;
extern int g_hudFontLang;
extern unsigned long g_hudSubFont;
extern int g_hudSubFontTall;
extern int g_uiSizePct;
extern int g_hudResolutionScaleRawPct;
extern bool g_optHudResolutionScale;
extern HudMatCache g_hudMat[kHudMatMax];
extern int g_hudMatN;
extern int g_hudMatCreatesThisPaint;
extern int g_hudMatCreateTotal;
extern int g_hudMatInvalidations;
extern int g_hudMatHealthCursor;
extern DWORD g_hudMatHealthAt;
extern bool g_hudMatTouchedThisPaint;
extern int g_hudMatNameHot[kHudMatMax];
extern int g_hudMatIdHot[kHudMatMax];
extern unsigned int g_surfTextureDrawFaults;
extern unsigned int g_surfTextureQueryFaults;
extern unsigned int g_surfTextureCreateFaults;
extern int g_texXhairId;
extern char g_texXhairBound[80];
extern int g_texXhairW, g_texXhairH;
extern int g_texXhairProbeMisses;
extern unsigned int g_texXhairInvalidations;
extern int g_texXhairRecoveryCount;
extern char g_texXhairRecoveryBlockedMat[80];
extern char g_gameL4d2Dir[];
extern DWORD g_texXhairProbeAt;
static constexpr int kTexXhairRecoveryMax = 4;

void* g_surf = nullptr;
thread_local SurfPaintDrawingScope* g_surfPaintDrawingScope = nullptr;

constexpr int kHudMatCreateBudgetPerPaint = 2;
constexpr int kHudMatCreateLifeMax = 128;
constexpr int kHudMatSoftInvalidationLifeMax = 64;

static void SurfHudMatQuerySize(int texId, int* tw, int* th);
static bool SurfDrawingTouch();
void SurfEnsureFont(int tall);
void SurfText(int x, int y, COLORREF rgb, const wchar_t* text);


void ClampHudAbsCoord(bool abs, int* ox, int* oy, int oxLo, int oxHi) {
	if (!ox || !oy) return;
	if (abs) {
		if (*ox < 0) *ox = 0;
		if (*oy < 0) *oy = 0;
		if (*ox > 7680) *ox = 7680;
		if (*oy > 4320) *oy = 4320;
		return;
	}
	if (*ox < oxLo) *ox = oxLo;
	if (*ox > oxHi) *ox = oxHi;
	if (*oy < 0) *oy = 0;
	if (*oy > 600) *oy = 600;
}
void HudPlacePanel(int sw, int sh, int pw, int ph, int align, int ox, int oy, int* x, int* y) {
	int px = ox, py = oy;
	if (align == 4 || align == 5)
		px = (sw - pw) / 2 + ox;
	else if (align == 1 || align == 3)
		px = sw - pw - ox;
	if (align == 2 || align == 3 || align == 5)
		py = sh - ph - oy;
	if (px < 0) px = 0;
	if (py < 0) py = 0;
	if (px + pw > sw) px = sw - pw;
	if (py + ph > sh) py = sh - ph;
	*x = px;
	*y = py;
}

void HudPlaceAbs(int sw, int sh, int pw, int ph, int ox, int oy, int* x, int* y) {
	int px = ox, py = oy;
	if (px < 0) px = 0;
	if (py < 0) py = 0;
	if (pw > 0 && px + pw > sw) px = sw - pw;
	if (ph > 0 && py + ph > sh) py = sh - ph;
	if (px < 0) px = 0;
	if (py < 0) py = 0;
	*x = px;
	*y = py;
}

void HudFinalizePos(bool* abs, int* ox, int* oy, int align, int sw, int sh, int pw, int ph, int* x, int* y) {
	if (!abs || !ox || !oy || !x || !y) return;
	if (!*abs) {
		HudPlacePanel(sw, sh, pw, ph, align, *ox, *oy, x, y);
		*ox = *x;
		*oy = *y;
		*abs = true;
		RequestDeferredSettingsSave(GetTickCount() + 800);
		return;
	}
	HudPlaceAbs(sw, sh, pw, ph, *ox, *oy, x, y);
}


int HudClampScale(int s) {
	if (s < kHudScaleMin) s = kHudScaleMin;
	if (s > kHudScaleMax) s = kHudScaleMax;
	s = ((s + kHudScaleStep / 2) / kHudScaleStep) * kHudScaleStep;
	if (s < kHudScaleMin) s = kHudScaleMin;
	return s;
}

int HudScalePx(int base, int scalePct) {
	const int s = HudClampScale(scalePct);
	const int autoPct = g_hudResolutionScalePct;
	int n = (base * s * autoPct + 5000) / 10000;
	return n < 1 ? 1 : n;
}

bool MenuEnsureSurf() {
	if (g_surf) return true;
	g_surf = GetIface("vguimatsurface.dll", "VGUI_Surface031");
	return g_surf && IfaceAlive(g_surf);
}

static thread_local bool g_surfScreenPaintCacheActive = false;
static thread_local bool g_surfScreenPaintCacheKnown = false;
static thread_local int g_surfScreenPaintCacheW = 0;
static thread_local int g_surfScreenPaintCacheH = 0;

SurfScreenPaintCacheScope::SurfScreenPaintCacheScope()
	: prevActive(g_surfScreenPaintCacheActive), prevKnown(g_surfScreenPaintCacheKnown),
	prevW(g_surfScreenPaintCacheW), prevH(g_surfScreenPaintCacheH) {
	g_surfScreenPaintCacheActive = true;
	g_surfScreenPaintCacheKnown = false;
}
SurfScreenPaintCacheScope::~SurfScreenPaintCacheScope() {
	g_surfScreenPaintCacheActive = prevActive;
	g_surfScreenPaintCacheKnown = prevKnown;
	g_surfScreenPaintCacheW = prevW;
	g_surfScreenPaintCacheH = prevH;
}
int HudSmLayoutBase(int layoutMain) {
	int sm = layoutMain * 3 / 4;
	if (sm < 16) sm = 16;
	return sm;
}

// CMatSystemSurface::StartDrawing / FinishDrawing are non-virtual. During
// V_RenderVGuiOnly (loading image) EngineVGui::Paint closes the surface context
// before returning, so post-Paint ISurface draws are no-ops unless we reopen it.
// Resolved once from vguimatsurface.dll (L4D2 binary layout verified locally).
using SurfDrawingFn = void(__thiscall*)(void*);
static SurfDrawingFn g_surfStartDrawing = nullptr;
static SurfDrawingFn g_surfFinishDrawing = nullptr;
static volatile uint8_t* g_surfInDrawing = nullptr;
static int g_surfDrawingResolved = 0; // 0 unknown, 1 ok, -1 fail
using SurfGetPanelFn = unsigned int(__thiscall*)(void*);
using SurfPushPanelFn = void(__thiscall*)(void*, unsigned int, bool);
using SurfPopPanelFn = void(__thiscall*)(void*, unsigned int);
static SurfGetPanelFn g_surfGetDrawingPanel = nullptr;
static SurfPushPanelFn g_surfPushDrawingPanel = nullptr;
static SurfPopPanelFn g_surfPopDrawingPanel = nullptr;
static SurfDrawingFn g_surfFlushDrawingText = nullptr;
static int g_surfDrawingPanelResolved = 0;
static thread_local unsigned int g_surfOwnedDrawingPanel = 0;

static bool SurfEnsureDrawingPanelFns() {
	if (g_surfDrawingPanelResolved) return g_surfDrawingPanelResolved > 0;
	g_surfDrawingPanelResolved = -1;
	HMODULE mod = GetModuleHandleA("vguimatsurface.dll");
	if (!mod || !g_surf) return false;
	__try {
		auto* base = reinterpret_cast<const uint8_t*>(mod);
		auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
		if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
		auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
		if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
		const size_t imageBytes = nt->OptionalHeader.SizeOfImage;
		const int slots[] = { kSurfGetEmbeddedPanel, 8, 9, 24 };
		const size_t spans[] = { 7, 0x13E, 0x9B, 0x83 };
		const uint8_t* fn[4]{};
		for (int i = 0; i < 4; ++i) {
			fn[i] = reinterpret_cast<const uint8_t*>(VGet(g_surf, slots[i]));
			const uintptr_t addr = reinterpret_cast<uintptr_t>(fn[i]);
			const uintptr_t first = reinterpret_cast<uintptr_t>(base);
			if (!fn[i] || addr < first || addr - first >= imageBytes
				|| spans[i] > imageBytes - (addr - first) || !IsExec((void*)fn[i])) return false;
		}
		// Verified retail x86 root getter / PushMakeCurrent / PopMakeCurrent /
		// DrawFlushText. Older L4D2 has no SDK-2013 Get/SetClippingRect extension.
		static const uint8_t root[] = { 0x8B,0x81,0x44,0x02,0,0,0xC3 };
		static const uint8_t push[] = { 0x55,0x8B,0xEC,0x83,0xEC,0x3C,0xA1 };
		static const uint8_t pop[] = { 0x56,0x57,0x8B,0xF9,0x83,0xBF,0xA4,0x02,0x01,0,0 };
		static const uint8_t flush[] = { 0x55,0x8B,0xEC,0x51,0x56,0x8B,0xF1,0x83,0xBE,0xA4,0x02,0x01,0,0 };
		static const uint8_t ret8[] = { 0xC2,8,0 }, ret4[] = { 0xC2,4,0 };
		if (memcmp(fn[0], root, sizeof(root)) || memcmp(fn[1], push, sizeof(push))
			|| memcmp(fn[2], pop, sizeof(pop)) || memcmp(fn[3], flush, sizeof(flush))
			|| memcmp(fn[1] + 0x13B, ret8, sizeof(ret8))
			|| memcmp(fn[2] + 0x98, ret4, sizeof(ret4)) || fn[3][0x82] != 0xC3) return false;
		g_surfGetDrawingPanel = reinterpret_cast<SurfGetPanelFn>(const_cast<uint8_t*>(fn[0]));
		g_surfPushDrawingPanel = reinterpret_cast<SurfPushPanelFn>(const_cast<uint8_t*>(fn[1]));
		g_surfPopDrawingPanel = reinterpret_cast<SurfPopPanelFn>(const_cast<uint8_t*>(fn[2]));
		g_surfFlushDrawingText = reinterpret_cast<SurfDrawingFn>(const_cast<uint8_t*>(fn[3]));
		g_surfDrawingPanelResolved = 1;
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

static uint8_t* SurfDrawingSharedFlag(const uint8_t* start, const uint8_t* finish,
	const uint8_t* base, size_t imageBytes) {
	uint8_t* found = nullptr;
	for (size_t i = 0; i + 7 <= 0x100; ++i) {
		if (start[i] != 0xC6 || start[i + 1] != 0x05 || start[i + 6] != 1) continue;
		uint32_t address = 0;
		memcpy(&address, start + i + 2, sizeof(address));
		if ((uintptr_t)address < (uintptr_t)base || (uintptr_t)address - (uintptr_t)base >= imageBytes) continue;
		for (size_t j = 0; j + 7 <= 0xC0; ++j) {
			if (finish[j] != 0xC6 || finish[j + 1] != 0x05 || finish[j + 6] != 0) continue;
			uint32_t other = 0;
			memcpy(&other, finish + j + 2, sizeof(other));
			if (other != address) continue;
			if (found && found != (uint8_t*)(uintptr_t)address) return nullptr;
			found = (uint8_t*)(uintptr_t)address;
		}
	}
	return found;
}

bool SurfEnsureDrawingFns() {
	if (g_surfDrawingResolved) return g_surfDrawingResolved > 0;
	g_surfDrawingResolved = -1;
	HMODULE mod = GetModuleHandleA("vguimatsurface.dll");
	if (!mod) return false;
	auto* dos = (IMAGE_DOS_HEADER*)mod;
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
	auto* nt = (IMAGE_NT_HEADERS*)((uint8_t*)mod + dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
	uint8_t* base = (uint8_t*)mod;
	const size_t n = nt->OptionalHeader.SizeOfImage;
	// Prologue shared by several nearby helpers; the real StartDrawing also
	// stores g_bInDrawing=1 (C6 05 .. 01). First hit alone is a FALSE match.
	static const uint8_t kStart[] = {
		0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68, 0, 0, 0, 0,
		0x64, 0xA1, 0, 0, 0, 0, 0x50, 0x83, 0xEC, 0x14, 0x56, 0x57
	};
	static const char kStartMask[] = "xxxxxx????xx????xxxxxx";
	const size_t m = sizeof(kStart);
	const uint8_t* start = nullptr;
	const uint8_t* finish = nullptr;
	uint8_t* flag = nullptr;
	const auto* sections = IMAGE_FIRST_SECTION(nt);
	for (unsigned int si = 0; si < nt->FileHeader.NumberOfSections; ++si) {
		const auto& section = sections[si];
		if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
		const size_t first = section.VirtualAddress;
		if (first >= n) continue;
		const size_t span = section.Misc.VirtualSize < n - first ? section.Misc.VirtualSize : n - first;
		// Only executable sections; every function-body read remains inside it.
		for (size_t i = first; i + 0x4C0 <= first + span; ++i) {
			bool ok = true;
			for (size_t j = 0; j < m; ++j) {
				if (kStartMask[j] == 'x' && base[i + j] != kStart[j]) { ok = false; break; }
			}
			if (!ok) continue;
			const uint8_t* cand = base + i;
			if (!IsExec((void*)cand)) continue;
			for (const uint8_t* p = cand + 0x100; p < cand + 0x400; ++p) {
				if (p[0] != 0x55 || p[1] != 0x8B || p[2] != 0xEC || p[3] != 0x6A || p[4] != 0xFF)
					continue;
				if (!IsExec((void*)p)) continue;
				uint8_t* shared = SurfDrawingSharedFlag(cand, p, base, n);
				if (!shared) continue;
				MEMORY_BASIC_INFORMATION mbi{};
				if (!skmem::Query(shared, &mbi, (uintptr_t)_ReturnAddress()) || mbi.State != MEM_COMMIT
					|| (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS))
					|| !(mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) continue;
				// Reject ambiguous function pairs instead of accepting the first SEH.
				if (start && (start != cand || finish != p || flag != shared)) return false;
				start = cand; finish = p; flag = shared;
			}
		}
	}
	if (!start || !finish || !flag) {
		Log("surf: unique StartDrawing/FinishDrawing/shared flag not found");
		return false;
	}
	g_surfStartDrawing = (SurfDrawingFn)start;
	g_surfFinishDrawing = (SurfDrawingFn)finish;
	g_surfInDrawing = flag;
	g_surfDrawingResolved = 1;
	Log("chapstats: StartDrawing=%p FinishDrawing=%p", start, finish);
	return true;
}

static bool SurfDrawingBegin(bool* owned) {
	if (!owned) return false;
	*owned = false;
	if (!MenuEnsureSurf() || !SurfEnsureDrawingFns() || !g_surfInDrawing
		|| !SurfEnsureDrawingPanelFns()) return false;
	__try {
		// Retail PaintTraverseEx uses this same ownership rule: an already open
		// context is borrowed, never restarted or finished by the nested caller.
		if (*g_surfInDrawing) return true;
		// Query the current factory-owned root each acquisition; never retain its
		// VPANEL across maps. StartDrawing alone leaves the old software clip bounds.
		const unsigned int panel = g_surfGetDrawingPanel(g_surf);
		if (!panel) return false;
		g_surfStartDrawing(g_surf);
		*owned = *g_surfInDrawing != 0;
		if (*owned) {
			g_surfPushDrawingPanel(g_surf, panel, false);
			g_surfOwnedDrawingPanel = panel;
		}
		return *owned;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_surfDrawingResolved = -1;
		return false;
	}
}

static void SurfDrawingEnd(bool owned) {
	if (!owned || !g_surf || !g_surfFinishDrawing || !g_surfInDrawing) return;
	const unsigned int panel = g_surfOwnedDrawingPanel;
	g_surfOwnedDrawingPanel = 0;
	// Retail Pop submits pending glyphs before changing the panel coordinates.
	__try { if (*g_surfInDrawing && panel) g_surfPopDrawingPanel(g_surf, panel); }
	__except (EXCEPTION_EXECUTE_HANDLER) { g_surfDrawingResolved = -1; }
	__try { if (*g_surfInDrawing) g_surfFinishDrawing(g_surf); }
	__except (EXCEPTION_EXECUTE_HANDLER) { g_surfDrawingResolved = -1; }
}

static void SurfDrawingFlushText() {
	if (!g_surf || !g_surfFlushDrawingText || !g_surfInDrawing) return;
	__try { if (*g_surfInDrawing) g_surfFlushDrawingText(g_surf); }
	__except (EXCEPTION_EXECUTE_HANDLER) { g_surfDrawingResolved = -1; }
}

SurfPaintDrawingScope::SurfPaintDrawingScope() : previous(g_surfPaintDrawingScope) {
	g_surfPaintDrawingScope = this;
}
bool SurfPaintDrawingScope::Touch() {
	if (!active || ready) return true;
	ready = SurfDrawingBegin(&owned);
	return ready;
}
void SurfPaintDrawingScope::Suspend() {
	SurfFillFlush();
	if (ready && !owned) SurfDrawingFlushText();
	SurfDrawingEnd(owned);
	SurfDrawColorInvalidate();
	ready = owned = false;
}
SurfPaintDrawingScope::~SurfPaintDrawingScope() {
	Suspend();
	g_surfPaintDrawingScope = previous;
}
static bool SurfDrawingTouch() {
	return !g_surfPaintDrawingScope || g_surfPaintDrawingScope->Touch();
}

SurfDrawingLease::SurfDrawingLease() { ready = SurfDrawingTouch() && SurfDrawingBegin(&owned); }
SurfDrawingLease::~SurfDrawingLease() { SurfFillFlush(); SurfDrawingEnd(owned); SurfDrawColorInvalidate(); }

bool SurfGetScreenSize(int* sw, int* sh) {
	if (!g_surf || !sw || !sh) return false;
	if (g_surfScreenPaintCacheActive && g_surfScreenPaintCacheKnown) {
		*sw = g_surfScreenPaintCacheW;
		*sh = g_surfScreenPaintCacheH;
		return true;
	}
	using SzFn = void(__thiscall*)(void*, int*, int*);
	static SzFn s_fn = nullptr;
	if (!s_fn) {
		s_fn = (SzFn)VGet(g_surf, kVmtSurfGetScreenSize);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return false;
		}
	}
	s_fn(g_surf, sw, sh);
	const bool valid = *sw >= 80 && *sh >= 80;
	if (valid && g_surfScreenPaintCacheActive) {
		g_surfScreenPaintCacheW = *sw;
		g_surfScreenPaintCacheH = *sh;
		g_surfScreenPaintCacheKnown = true;
	}
	return valid;
}

// Raw height-based pct (always refreshed). Master switch copies it into
// g_hudResolutionScalePct; TAB / chapter panels may use the raw value via their
// own opt so they stay readable on 1440p/4K when the master switch is off.
void HudRefreshResolutionScale() {
	int raw = 100;
	int sw = 0, sh = 0;
	if (SurfGetScreenSize(&sw, &sh)) {
		(void)sw;
		raw = (sh * 100 + 540) / 1080;
		raw = ((raw + 2) / 5) * 5;
		if (raw < 65) raw = 65;
		if (raw > 200) raw = 200;
	}
	g_hudResolutionScaleRawPct = raw;
	g_hudResolutionScalePct = g_optHudResolutionScale ? raw : 100;
}

// Per-panel resolution factor: never stacks with the master switch (uses the same
// raw pct once). panelOpt=false => 100% (manual size only).
int HudScalePxPanel(int base, int scalePct, bool panelResScale) {
	const int s = HudClampScale(scalePct);
	const int autoPct = panelResScale ? g_hudResolutionScaleRawPct : 100;
	int n = (base * s * autoPct + 5000) / 10000;
	return n < 1 ? 1 : n;
}

// Bounded same-color queue preserves layering across text/icons and color changes.
// Retail DrawFilledRectArray ignores failed clipping and emits inverted rects;
// submit through DrawFilledRect, which skips fully clipped geometry.
static constexpr int kSurfFillBatchMax = 32;
struct SurfFillRect { int x0, y0, x1, y1; };
// GDI menu drawing runs on its own UI thread and calls the same helpers. Its
// flush/invalidate must never consume another thread's Surface geometry/state.
static thread_local SurfFillRect g_surfFillBatch[kSurfFillBatchMax];
static thread_local int g_surfFillBatchN = 0;
static thread_local bool g_surfDrawColorValid = false;
static thread_local int g_surfDrawColorR = 0;
static thread_local int g_surfDrawColorG = 0;
static thread_local int g_surfDrawColorB = 0;
static thread_local int g_surfDrawColorA = 0;

static void SurfFillEmitImmediate(int x0, int y0, int x1, int y1) {
	if (!g_surf || !SurfDrawingTouch()) return;
	using Fn = void(__thiscall*)(void*, int, int, int, int);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!g_surf) return;
		s_fn = (Fn)VGet(g_surf, kVmtSurfDrawFilledRect);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return;
		}
	}
	s_fn(g_surf, x0, y0, x1, y1);
}

void SurfFillFlush() {
	const int n = g_surfFillBatchN;
	if (n <= 0) return;
	g_surfFillBatchN = 0;
	if (!g_surf || !SurfDrawingTouch()) return;
	for (int i = 0; i < n; ++i)
		SurfFillEmitImmediate(g_surfFillBatch[i].x0, g_surfFillBatch[i].y0,
			g_surfFillBatch[i].x1, g_surfFillBatch[i].y1);
}

void SurfDrawColorInvalidate() {
	g_surfDrawColorValid = false;
}

void SurfColor(int r, int g, int b, int a) {
	if (MenuGdiNow()) {
		SurfFillFlush();
		g_surfDrawColorValid = false;
		g_menuGdiR = r;
		g_menuGdiG = g;
		g_menuGdiB = b;
		return;
	}
	if (!g_surf || !SurfDrawingTouch()) return;
	if (g_surfDrawColorValid && g_surfDrawColorR == r && g_surfDrawColorG == g
		&& g_surfDrawColorB == b && g_surfDrawColorA == a)
		return;
	SurfFillFlush();
	using Fn = void(__thiscall*)(void*, int, int, int, int);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!g_surf) return;
		s_fn = (Fn)VGet(g_surf, kVmtSurfDrawSetColor);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return;
		}
	}
	s_fn(g_surf, r, g, b, a);
	g_surfDrawColorValid = true;
	g_surfDrawColorR = r;
	g_surfDrawColorG = g;
	g_surfDrawColorB = b;
	g_surfDrawColorA = a;
}

void SurfClearTexture() {
	SurfFillFlush();
	if (!g_surf || !SurfDrawingTouch()) return;
	using Fn = void(__thiscall*)(void*, int);
	static Fn s_checked = nullptr;
	static bool s_valid = false;
	auto fn = (Fn)VGet(g_surf, kVmtSurfDrawSetTexture);
	if (fn != s_checked) {
		s_checked = fn;
		s_valid = fn && IsExec((void*)fn);
	}
	if (s_valid) fn(g_surf, 0);
}

void SurfFill(int x0, int y0, int x1, int y1) {
	if (MenuGdiNow()) {
		SurfFillFlush();
		g_surfDrawColorValid = false;
		if (x1 < x0) { int t = x0; x0 = x1; x1 = t; }
		if (y1 < y0) { int t = y0; y0 = y1; y1 = t; }
		RECT rc{ x0, y0, x1, y1 };
		HBRUSH br = CreateSolidBrush(RGB(g_menuGdiR, g_menuGdiG, g_menuGdiB));
		FillRect(g_menuPaintDc, &rc, br);
		DeleteObject(br);
		return;
	}
	if (!g_surf || !SurfDrawingTouch()) return;
	if (g_surfFillBatchN >= kSurfFillBatchMax)
		SurfFillFlush();
	SurfFillRect& slot = g_surfFillBatch[g_surfFillBatchN++];
	slot.x0 = x0;
	slot.y0 = y0;
	slot.x1 = x1;
	slot.y1 = y1;
}
bool SurfTryTextureSize(int id, int* tw, int* th) {
	if (tw) *tw = 0;
	if (th) *th = 0;
	if (id < 0 || !g_surf || !tw || !th) return false;
	using GetSizeFn = void(__thiscall*)(void*, int, int*, int*);
	auto getSize = (GetSizeFn)VGet(g_surf, kVmtSurfDrawGetTextureSize);
	if (!getSize || !IsExec((void*)getSize)) return false;
	int w = 0, h = 0;
	__try {
		getSize(g_surf, id, &w, &h);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		++g_surfTextureQueryFaults;
		return false;
	}
	if (w <= 0 || h <= 0) return false;
	*tw = w;
	*th = h;
	return true;
}
bool SurfDrawTexturedUv(int x0, int y0, int x1, int y1, int id, float s0, float t0, float s1, float t1) {
	SurfFillFlush();
	if (id < 0 || !g_surf || !SurfDrawingTouch()) return false;
	using SetTexFn = void(__thiscall*)(void*, int);
	using SubFn = void(__thiscall*)(void*, int, int, int, int, float, float, float, float);
	static SetTexFn s_setTex = nullptr;
	static SubFn s_sub = nullptr;
	static bool s_init = false;
	if (!s_init) {
		s_init = true;
		if (!g_surf) {
			s_init = false;
			return false;
		}
		s_setTex = (SetTexFn)VGet(g_surf, kVmtSurfDrawSetTexture);
		s_sub = (SubFn)VGet(g_surf, kVmtSurfDrawTexturedSubRect);
		if (!s_setTex || !IsExec((void*)s_setTex)) s_setTex = nullptr;
		if (!s_sub || !IsExec((void*)s_sub)) {
			s_sub = nullptr;
			Log("surf: DrawTexturedSubRect missing — icons will not draw");
		}
	}
	if (!s_setTex || !s_sub) return false;
	__try {
		s_setTex(g_surf, id);
		s_sub(g_surf, x0, y0, x1, y1, s0, t0, s1, t1);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		++g_surfTextureDrawFaults;
		SurfTextureFaulted(id, true);
		return false;
	}
	return true;
}

void SurfDrawTextured(int x0, int y0, int x1, int y1, int id) {
	SurfDrawTexturedUv(x0, y0, x1, y1, id, 0.f, 0.f, 1.f, 1.f);
}

SurfRgbaTextureFactory SurfFindRgbaTextureFactory() {
	using Create = SurfRgbaTextureFactory::CreateId;
	auto createId = (Create)VGet(g_surf, kVmtSurfCreateNewTextureID);
	void* upload = VGet(g_surf, kVmtSurfDrawSetTextureRGBA);
	if (!createId || !IsExec((void*)createId) || !upload || !IsExec(upload)) return {};
	return { createId, g_surf };
}

// hardwareFilter: 0 = point (1:1 GDI+), 1 = bilinear (2x downsample).
// Restore ESP: L4D2 may pop 4 args even if the Necola header lists 6.
void __declspec(noinline) SurfSetTextureRGBA(int id, const unsigned char* rgba, int wide, int tall, int hwFilter) {
	void* surf = g_surf;
	void* fn = (surf && id >= 0 && rgba && wide > 0 && tall > 0)
		? VGet(surf, kVmtSurfDrawSetTextureRGBA) : nullptr;
	if (!fn || !IsExec(fn))
		return;
	__asm {
		mov eax, fn
		mov ecx, surf
		push ebx
		mov ebx, esp
		push 1
		push hwFilter
		push tall
		push wide
		push rgba
		push id
		call eax
		mov esp, ebx
		pop ebx
	}
}

bool SkeetoNavUploadRgba(int id,const unsigned char* data,int width,int height) {
	if (!MenuEnsureSurf() || !data || id <= 0 || width <= 0 || height <= 0) return false;
	void* fn = VGet(g_surf, kVmtSurfDrawSetTextureRGBA);
	if (!fn || !IsExec(fn)) return false;
	// Family A: DrawSetTextureRGBA can AV in materialsystem on a stale id.
	__try {
		SurfSetTextureRGBA(id, data, width, height, 1);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

bool SurfSetTextureBGRX(int id, const unsigned char* bgrx, int wide, int tall) {
	// Source ImageFormat enum: BGRX8888 = 15. Surface031 exposes the explicit
	// format upload at slot 116, so the video fallback does not channel-swap.
	// Source ImageFormat_t: 15 = DXT5, 16 = BGRX8888. Passing 15 makes raw
	// raster frames look like green compressed-texture garbage on Surface fallback.
	static constexpr int kImageFormatBgrx8888 = 16;
	using Fn = void(__thiscall*)(void*, int, const unsigned char*, int, int, int);
	void* raw = (g_surf && id >= 0 && bgrx && wide > 0 && tall > 0)
		? VGet(g_surf, kVmtSurfDrawSetTextureRGBAEx) : nullptr;
	if (!raw || !IsExec(raw)) return false;
	__try { ((Fn)raw)(g_surf, id, bgrx, wide, tall, kImageFormatBgrx8888); }
	__except (EXCEPTION_EXECUTE_HANDLER) { return false; }
	return true;
}
void SurfOutline(int x0, int y0, int x1, int y1) {
	SurfFillFlush();
	if (MenuGdiNow()) {
		HPEN pen = CreatePen(PS_SOLID, 1, RGB(g_menuGdiR, g_menuGdiG, g_menuGdiB));
		HGDIOBJ oldPen = SelectObject(g_menuPaintDc, pen);
		HGDIOBJ oldBr = SelectObject(g_menuPaintDc, GetStockObject(NULL_BRUSH));
		Rectangle(g_menuPaintDc, x0, y0, x1, y1);
		SelectObject(g_menuPaintDc, oldBr);
		SelectObject(g_menuPaintDc, oldPen);
		DeleteObject(pen);
		return;
	}
	if (!g_surf || !SurfDrawingTouch()) return;
	using Fn = void(__thiscall*)(void*, int, int, int, int);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!g_surf) return;
		s_fn = (Fn)VGet(g_surf, kVmtSurfDrawOutlinedRect);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return;
		}
	}
	s_fn(g_surf, x0, y0, x1, y1);
}

void SurfLine(int x0, int y0, int x1, int y1) {
	SurfFillFlush();
	if (MenuGdiNow()) {
		HPEN pen = CreatePen(PS_SOLID, 1, RGB(g_menuGdiR, g_menuGdiG, g_menuGdiB));
		HGDIOBJ oldPen = SelectObject(g_menuPaintDc, pen);
		MoveToEx(g_menuPaintDc, x0, y0, nullptr);
		LineTo(g_menuPaintDc, x1, y1);
		SelectObject(g_menuPaintDc, oldPen);
		DeleteObject(pen);
		return;
	}
	if (!g_surf || !SurfDrawingTouch()) return;
	using Fn = void(__thiscall*)(void*, int, int, int, int);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		if (!g_surf) return;
		s_fn = (Fn)VGet(g_surf, kVmtSurfDrawLine);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return;
		}
	}
	s_fn(g_surf, x0, y0, x1, y1);
}

// L4D2 ClientScheme "Default" uses Tahoma. L4N remaps SetFontGlyphSet("Tahoma")
// to the user-picked system face — so SKT must request Tahoma on the ISurface
// path (never hardcode YaHei), otherwise L4N font changes are bypassed.
static const char kGameUiFontFace[] = "Tahoma";
static wchar_t g_gdiFontFaceW[96] = L"Tahoma";
static bool g_gdiFontFaceReady = false;

static void SurfResolveGdiFontFace() {
	if (g_gdiFontFaceReady) return;
	g_gdiFontFaceReady = true;
	wcsncpy(g_gdiFontFaceW, L"Tahoma", 95);
	g_gdiFontFaceW[95] = 0;
	// GDI cannot hit L4N's SetFontGlyphSet hook — mirror neko/config.vdf remap if present.
	if (!g_gameL4d2Dir[0]) return;
	char path[MAX_PATH]{};
	snprintf(path, sizeof(path), "%s\\neko\\config.vdf", g_gameL4d2Dir);
	FILE* f = nullptr;
	if (fopen_s(&f, path, "rb") != 0 || !f) return;
	char buf[4096]{};
	const size_t n = fread(buf, 1, sizeof(buf) - 1, f);
	fclose(f);
	if (!n) return;
	buf[n] = 0;
	const char* p = buf;
	while ((p = strstr(p, "\"Tahoma\"")) != nullptr) {
		const char* hit = p;
		const char* line = hit;
		while (line > buf && line[-1] != '\n' && line[-1] != '\r') --line;
		bool commented = false;
		for (const char* c = line; c < hit; ++c) {
			if (c[0] == '/' && c[1] == '/') { commented = true; break; }
		}
		p = hit + 8;
		if (commented) continue;
		while (*p == ' ' || *p == '\t') ++p;
		if (*p != '"') continue;
		++p;
		char face[96]{};
		int i = 0;
		while (*p && *p != '"' && i < 95) face[i++] = *p++;
		face[i] = 0;
		if (i > 0 && _stricmp(face, "Tahoma") != 0) {
			MultiByteToWideChar(CP_UTF8, 0, face, -1, g_gdiFontFaceW, 96);
			g_gdiFontFaceW[95] = 0;
			Log("hud font GDI face from L4N config: %s", face);
			return;
		}
	}
}

void SurfEnsureFont(int tall) {
	if (tall < 12) tall = 12;
	// Menu scale is based on a 1080p reference. 2K/4K must be allowed to grow
	// the font together with the panel instead of stopping at the old 32px cap.
	if (tall > 64) tall = 64;
	if (MenuGdiNow()) {
		if (!g_menuGdiFont || g_menuGdiFontTall != tall) {
			if (g_menuGdiFont) {
				DeleteObject(g_menuGdiFont);
				g_menuGdiFont = nullptr;
			}
			SurfResolveGdiFontFace();
			g_menuGdiFont = CreateFontW(tall, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
				DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
				DEFAULT_PITCH | FF_DONTCARE, g_gdiFontFaceW);
			g_menuGdiFontTall = tall;
		}
		g_menuFont = 1;
		g_menuFontTall = tall;
		g_menuFontFlags = g_uiOutline ? kFontFlagOutline : kFontFlagAntiAlias;
		if (g_menuGdiFont)
			SelectObject(g_menuPaintDc, g_menuGdiFont);
		return;
	}
	const int flags = g_uiOutline ? kFontFlagOutline : kFontFlagAntiAlias;
	static SurfOwnedHudFont menuFont;
	g_menuFont = SurfAcquireOwnedHudFont(menuFont, tall, 700, flags);
	if (!g_menuFont) return;
	g_menuFontTall = tall;
	g_menuFontFlags = flags;
}

int SurfMenuTrackPx() {
	if (!g_uiOutline) return 0;
	const int t = g_uiFont;
	if (t >= 22) return 2;
	if (t >= 20) return 1;
	return 0;
}

int SurfGlyphAdvance(unsigned long font, wchar_t ch) {
	if (MenuGdiNow()) {
		SIZE sz{};
		wchar_t one[2] = { ch, 0 };
		if (GetTextExtentPoint32W(g_menuPaintDc, one, 1, &sz) && sz.cx > 0)
			return sz.cx;
		return (g_menuFontTall > 0 ? g_menuFontTall : 16);
	}
	using SzFn = void(__thiscall*)(void*, unsigned long, const wchar_t*, int*, int*);
	static SzFn s_sz = nullptr;
	static bool s_init = false;
	if (!s_init) {
		s_init = true;
		if (!g_surf) {
			s_init = false;
			return 0;
		}
		s_sz = (SzFn)VGet(g_surf, kVmtSurfGetTextSize);
		if (s_sz && !IsExec((void*)s_sz)) s_sz = nullptr;
	}
	if (s_sz) {
		wchar_t one[2] = { ch, 0 };
		int w = 0, h = 0;
		s_sz(g_surf, font, one, &w, &h);
		if (w > 0) return w;
	}
	return (g_menuFontTall > 0 ? g_menuFontTall : 16);
}

void SurfTextAt(unsigned long font, int x, int y, COLORREF rgb, const wchar_t* text) {
	if (!text || !text[0]) return;
	SurfFillFlush();
	if (MenuGdiNow()) {
		SetBkMode(g_menuPaintDc, TRANSPARENT);
		if (g_menuGdiFont)
			SelectObject(g_menuPaintDc, g_menuGdiFont);
		const int track = SurfMenuTrackPx();
		const int nAll = (int)wcslen(text);
		if (track > 0)
			SetTextCharacterExtra(g_menuPaintDc, track);
		auto stamp = [&](int dx, int dy, COLORREF c) {
			SetTextColor(g_menuPaintDc, c);
			TextOutW(g_menuPaintDc, x + dx, y + dy, text, nAll);
		};
		if (g_uiOutline) {
			stamp(-1, 0, RGB(0, 0, 0));
			stamp(1, 0, RGB(0, 0, 0));
			stamp(0, -1, RGB(0, 0, 0));
			stamp(0, 1, RGB(0, 0, 0));
		}
		stamp(0, 0, rgb);
		if (track > 0)
			SetTextCharacterExtra(g_menuPaintDc, 0);
		return;
	}
	if (!font || !g_surf || !SurfDrawingTouch()) return;
	using FontFn = void(__thiscall*)(void*, unsigned long);
	using ColFn = void(__thiscall*)(void*, int, int, int, int);
	using PosFn = void(__thiscall*)(void*, int, int);
	using PrintFn = void(__thiscall*)(void*, const wchar_t*, int, int);
	auto setFont = (FontFn)VGet(g_surf, kVmtSurfDrawSetTextFont);
	auto setCol = (ColFn)VGet(g_surf, kVmtSurfDrawSetTextColor);
	auto setPos = (PosFn)VGet(g_surf, kVmtSurfDrawSetTextPos);
	auto print = (PrintFn)VGet(g_surf, kVmtSurfDrawPrintText);
	if (!setFont || !setCol || !setPos || !print) return;
	setFont(g_surf, font);
	setCol(g_surf, GetRValue(rgb), GetGValue(rgb), GetBValue(rgb), 255);
	const int track = (font == g_menuFont) ? SurfMenuTrackPx() : 0;
	if (track <= 0 || !text[1]) {
		setPos(g_surf, x, y);
		print(g_surf, text, (int)wcslen(text), 0);
		return;
	}
	int cx = x;
	wchar_t one[2] = { 0, 0 };
	for (const wchar_t* p = text; *p; ++p) {
		one[0] = *p;
		setPos(g_surf, cx, y);
		print(g_surf, one, 1, 0);
		cx += SurfGlyphAdvance(font, *p) + track;
	}
}

void SurfText(int x, int y, COLORREF rgb, const wchar_t* text) {
	SurfTextAt(g_menuFont, x, y, rgb, text);
}

int SurfTextWFont(unsigned long font, const wchar_t* text) {
	if (!text) return 0;
	if (MenuGdiNow()) {
		SIZE sz{};
		const int n = (int)wcslen(text);
		if (!GetTextExtentPoint32W(g_menuPaintDc, text, n, &sz))
			return n * (g_menuFontTall > 0 ? g_menuFontTall : 16);
		const int tr = SurfMenuTrackPx();
		if (n > 1 && tr > 0)
			sz.cx += tr * (n - 1);
		return sz.cx;
	}
	if (!font) return 0;
	using Fn = void(__thiscall*)(void*, unsigned long, const wchar_t*, int*, int*);
	static Fn s_fn = nullptr;
	if (!s_fn) {
		const int em = (g_menuFontTall > 0) ? g_menuFontTall : 16;
		if (!g_surf) return (int)wcslen(text) * em;
		s_fn = (Fn)VGet(g_surf, kVmtSurfGetTextSize);
		if (!s_fn || !IsExec((void*)s_fn)) {
			s_fn = nullptr;
			return (int)wcslen(text) * em;
		}
	}
	int w = 0, h = 0;
	s_fn(g_surf, font, text, &w, &h);
	if (font == g_menuFont) {
		const int n = (int)wcslen(text);
		const int tr = SurfMenuTrackPx();
		if (n > 1 && tr > 0)
			w += tr * (n - 1);
	}
	return w;
}

int SurfTextW(const wchar_t* text) {
	return SurfTextWFont(g_menuFont, text);
}
void SurfEnsureHudFont() {
	ClampElimHud();
	const int want = HudFontPx(g_elimFont);
	if (g_hudFont && g_hudFontTall == want && g_hudFontLang == UiHudLanguage(g_elimLang)) return;
	if (!g_surf) return;
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow;
	// Cached CreateFont — never raw-create on size/lang change (vgui2 CUtlRBTree overflow).
	static SurfOwnedHudFont hudFont;
	unsigned long f = SurfAcquireOwnedHudFont(hudFont, want, 700, flags);
	if (!f) return;
	g_hudFont = f;
	g_hudFontTall = want;
	g_hudFontLang = UiHudLanguage(g_elimLang);
}

// int ClockDateTall → skeeto_clock_hud.cpp

// void SurfEnsureClockFonts → skeeto_clock_hud.cpp

bool SurfApplyGlyphFace(void* surf,
	bool(__thiscall* glyph)(void*, unsigned long, const char*, int, int, int, int, int, int, int),
	unsigned long font, int tall, int weight, int flags, const char* face) {
	if (!surf || !glyph || !font) return false;
	// Tahoma first = stock ClientScheme + L4N remap key. FontManager still amalgamates
	// a CJK fallback for schinese when the face lacks those glyphs.
	if (glyph(surf, font, face ? face : kGameUiFontFace, tall, weight, 0, 0, flags, 0, 0))
		return true;
	static const char* const kFallback[] = { "Verdana", "Microsoft YaHei", "Arial" };
	for (int i = 0; i < (int)(sizeof(kFallback) / sizeof(kFallback[0])); ++i) {
		if (glyph(surf, font, kFallback[i], tall, weight, 0, 0, flags, 0, 0))
			return true;
	}
	return false;
}

unsigned long SurfMakeGameFontRaw(int tall, int weight, int flags, const char* face) {
	if (!g_surf) return 0;
	using CreateFn = unsigned long(__thiscall*)(void*);
	using GlyphFn = bool(__thiscall*)(void*, unsigned long, const char*, int, int, int, int, int, int, int);
	auto create = (CreateFn)VGet(g_surf, kVmtSurfCreateFont);
	auto glyph = (GlyphFn)VGet(g_surf, kVmtSurfSetFontGlyphSet);
	if (!create || !IsExec((void*)create) || !glyph || !IsExec((void*)glyph)) return 0;
	__try {
		unsigned long f = create(g_surf);
		if (f && SurfApplyGlyphFace(g_surf, glyph, f, tall, weight, flags, face)) return f;
	} __except (EXCEPTION_EXECUTE_HANDLER) {}
	return 0;
}

// Hold the font requests while a display-mode bounce is settling.
bool g_sktUiFontsHold = false;
int g_sktFontEpoch = 1;

bool SurfUiFontsHeld() { return g_sktUiFontsHold; }
int SurfUiFontEpoch() { return g_sktFontEpoch; }

unsigned long SurfCreateEscMenuFont(int tall, int weight) {
    return SurfMakeGameFontRaw(tall, weight, kFontFlagAntiAlias | kFontFlagDropShadow);
}

static bool SurfReconfigureOwnedFont(unsigned long font, int tall, int weight, int flags, const char* face = nullptr) {
    using GlyphFn = bool(__thiscall*)(void*, unsigned long, const char*, int, int, int, int, int, int, int);
    auto glyph = (GlyphFn)VGet(g_surf, kVmtSurfSetFontGlyphSet);
    if (!font || !glyph || !IsExec((void*)glyph)) return false;
    __try {
        return SurfApplyGlyphFace(g_surf, glyph, font, tall, weight, flags, face);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool SurfResizeEscMenuFont(unsigned long font, int tall, int weight) {
    return SurfReconfigureOwnedFont(font, tall, weight, kFontFlagAntiAlias | kFontFlagDropShadow);
}

static int SurfOwnedFontLinePx(unsigned long font, int requestedPx) {
	using Fn = int(__thiscall*)(void*, unsigned long);
	auto fn = (Fn)VGet(g_surf, kVmtSurfGetFontTall);
	if (!fn || !IsExec((void*)fn)) return requestedPx;
	const int linePx = fn(g_surf, font);
	return linePx > 0 ? linePx : requestedPx;
}

unsigned long SurfAcquireOwnedHudFont(SurfOwnedHudFont& slot, int tall, int weight, int flags, const char* face) {
	if (!g_surf || g_sktUiFontsHold) return 0;
	const int px = std::clamp(tall, kSurfOwnedFontMinPx, kSurfOwnedFontMaxPx);
	if (slot.epoch == g_sktFontEpoch && slot.px == px && slot.weight == weight
		&& slot.flags == flags && slot.face == face)
		return slot.handle;

	// Surface may retain the rasterized glyphs of an HFont after SetFontGlyphSet.
	// Share identical specifications and never change a handle to another size/style.
	// The feature-local slot makes the steady Paint path a lookup-free fast path.
	using Key = std::tuple<int, int, int, std::string_view>;
	struct Raster {
		unsigned long handle = 0;
		int linePx = 0;
		int epoch = 0;
	};
	static std::map<Key, Raster> fonts;
	auto& raster = fonts[{px, weight, flags, face ? face : ""}];
	if (raster.epoch != g_sktFontEpoch) {
		raster.epoch = g_sktFontEpoch;
		if (!raster.handle || !SurfReconfigureOwnedFont(raster.handle, px, weight, flags, face))
			raster.handle = SurfMakeGameFontRaw(px, weight, flags, face);
		raster.linePx = raster.handle ? SurfOwnedFontLinePx(raster.handle, px) : 0;
	}
	slot.handle = raster.handle;
	slot.linePx = raster.linePx;
	slot.px = px;
	slot.weight = weight;
	slot.flags = flags;
	slot.face = face;
	slot.epoch = g_sktFontEpoch;
	return slot.handle;
}

unsigned long HudAcquireLayoutFont(int layoutPx, SurfOwnedHudFont& slot, int weight) {
	return SurfAcquireOwnedHudFont(slot, layoutPx, weight, kFontFlagAntiAlias | kFontFlagDropShadow);
}

unsigned long SurfAcquireWorldNamesFont(int tall, int* linePx) {
	if (tall < 12 || tall > 22 || (tall & 1)) return 0;
	static SurfOwnedHudFont sizes[6];
	auto& slot = sizes[(tall - 12) / 2];
	const unsigned long font = SurfAcquireOwnedHudFont(slot, tall, 700,
		kFontFlagAntiAlias | kFontFlagDropShadow, "Microsoft YaHei");
	if (font) *linePx = slot.linePx;
	return font;
}

DWORD g_sktUiReloadNoticeUntil = 0;

// 多页菜单的翻页提示统一使用本字体和 RGB(255, 56, 56)，独占底部提示行。
// 新模块同时预留测量高度；不能仅在灰色操作说明里写“左右键翻页”。
// MenuPaintEngine 的 pageNav 可复用这一绘制约定。
unsigned long MenuOutlineTipFont(unsigned long* slot, int* epoch) {
	if (!slot || !epoch) return g_menuFont;
	if (*epoch != g_sktFontEpoch) {
		*slot = 0;
		*epoch = g_sktFontEpoch;
	}
	if (!*slot)
		*slot = SurfAcquireFixedFont<22, 800, kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline>();
	return *slot ? *slot : g_menuFont;
}

void SurfEnsureHudSubFont() {
	static constexpr int kHudSubFontPx = 20;
	const int want = HudFontPx(kHudSubFontPx);
	if (g_hudSubFont && g_hudSubFontTall == want) return;
	const int subFlags = kFontFlagAntiAlias | kFontFlagDropShadow;
	static SurfOwnedHudFont hudSubFont;
	unsigned long f = SurfAcquireOwnedHudFont(hudSubFont, want, 650, subFlags);
	if (f) { g_hudSubFont = f; g_hudSubFontTall = want; }
}
static void SurfHudMatQuerySize(int texId, int* tw, int* th);

static unsigned HudMatNameHash(const char* s) {
	unsigned h = 2166136261u;
	for (; s && *s; ++s) {
		unsigned char c = (unsigned char)*s;
		if (c >= 'A' && c <= 'Z') c = (unsigned char)(c - 'A' + 'a');
		h = (h ^ c) * 16777619u;
	}
	return h;
}

static void HudMatIndexOne(int i) {
	if (i < 0 || i >= g_hudMatN) return;
	g_hudMatNameHot[HudMatNameHash(g_hudMat[i].name) & (kHudMatMax - 1)] = i + 1;
	if (g_hudMat[i].id >= 0)
		g_hudMatIdHot[(unsigned)g_hudMat[i].id & (kHudMatMax - 1)] = i + 1;
}

static void HudMatDropAt(int at) {
	if (at < 0 || at >= g_hudMatN) return;
	for (int i = at; i + 1 < g_hudMatN; ++i)
		g_hudMat[i] = g_hudMat[i + 1];
	--g_hudMatN;
	if (g_hudMatN >= 0)
		g_hudMat[g_hudMatN] = {};
	if (g_hudMatHealthCursor > g_hudMatN)
		g_hudMatHealthCursor = 0;
	HudMatRebuildHot();
}

static void HudMatInvalidateAt(int at, bool allowRetry) {
	if (at < 0 || at >= g_hudMatN || g_hudMat[at].id < 0) return;
	g_hudMat[at].id = -1;
	g_hudMat[at].tw = 0;
	g_hudMat[at].th = 0;
	g_hudMat[at].probeMisses = 0;
	g_hudMat[at].rebind = false;
	g_hudMat[at].retry = allowRetry
		&& g_hudMatCreateTotal < kHudMatCreateLifeMax
		&& g_hudMatInvalidations < kHudMatSoftInvalidationLifeMax;
	++g_hudMatInvalidations;
	HudMatRebuildHot();
}

static bool HudMatRebindAt(int at) {
	if (at < 0 || at >= g_hudMatN) return false;
	HudMatCache& c = g_hudMat[at];
	if (c.id < 0 || !c.name[0] || !g_surf) return false;
	using SetFileFn = void(__thiscall*)(void*, int, const char*, int, bool);
	auto setFile = (SetFileFn)VGet(g_surf, kVmtSurfDrawSetTextureFile);
	if (!setFile || !IsExec((void*)setFile)) return false;
	__try {
		setFile(g_surf, c.id, c.name, 0, false);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		++g_surfTextureCreateFaults;
		return false;
	}
	int tw = 0, th = 0;
	SurfHudMatQuerySize(c.id, &tw, &th);
	if (tw <= 0 || th <= 0) return false;
	c.tw = tw;
	c.th = th;
	c.probeMisses = 0;
	c.rebind = false;
	c.retry = false;
	HudMatIndexOne(at);
	return true;
}

void SurfTextureFaulted(int id, bool immediate) {
	if (id < 0) return;
	if (id == g_texXhairId) {
		if (immediate) g_texXhairProbeMisses = 1;
		if (++g_texXhairProbeMisses >= 2) {
			++g_texXhairRecoveryCount;
			++g_texXhairInvalidations;
			if (g_texXhairRecoveryCount > kTexXhairRecoveryMax) {
				strncpy(g_texXhairRecoveryBlockedMat, g_texXhairBound,
					sizeof(g_texXhairRecoveryBlockedMat) - 1);
				g_texXhairRecoveryBlockedMat[sizeof(g_texXhairRecoveryBlockedMat) - 1] = 0;
			}
			g_texXhairId = -1;
			g_texXhairW = g_texXhairH = 0;
			g_texXhairProbeMisses = 0;
			g_texXhairProbeAt = 0;
		}
		return;
	}
	for (int i = 0; i < g_hudMatN; ++i) {
		if (g_hudMat[i].id != id) continue;
		if (g_hudMat[i].probeMisses == 0xFFu)
			g_hudMat[i].probeMisses = 0;
		// Draw faults must drop on first hit: L4N Crashpad can terminate before a second miss.
		if (immediate) g_hudMat[i].probeMisses = 1;
		if (++g_hudMat[i].probeMisses >= 2)
			HudMatInvalidateAt(i, true);
		return;
	}
}

static void SurfHudMatQuerySize(int texId, int* tw, int* th) {
	SurfTryTextureSize(texId, tw, th);
}

int SurfHudMat(const char* mat) {
	if (!mat || !mat[0] || !g_surf) return -1;
	g_hudMatTouchedThisPaint = true;
	const unsigned nameHash = HudMatNameHash(mat);
	const int hot = g_hudMatNameHot[nameHash & (kHudMatMax - 1)] - 1;
	int found = -1;
	if (hot >= 0 && hot < g_hudMatN && !_stricmp(g_hudMat[hot].name, mat))
		found = hot;
	if (found < 0) {
		for (int i = 0; i < g_hudMatN; ++i) {
			if (!_stricmp(g_hudMat[i].name, mat)) {
				found = i;
				break;
			}
		}
	}
	if (found >= 0) {
		g_hudMatNameHot[nameHash & (kHudMatMax - 1)] = found + 1;
		if (g_hudMat[found].id >= 0 && g_hudMat[found].rebind) {
			if (HudMatRebindAt(found))
				return g_hudMat[found].id;
			// Rebind failed (surface/material not ready): drop id, allow bounded recreate.
			HudMatInvalidateAt(found, true);
			return -1;
		}
		if (!(g_hudMat[found].id < 0 && g_hudMat[found].retry))
			return g_hudMat[found].id;
		// A previously valid engine texture failed two independent probes. Remove
		// only that cache record so the existing bounded creation path can lazily
		// bind it again; never wipe the whole process-lifetime cache.
		HudMatDropAt(found);
	}
	if (g_hudMatN >= kHudMatMax) {
		int w = 0;
		for (int r = 0; r < g_hudMatN; ++r) {
			if (g_hudMat[r].id >= 0) {
				if (w != r) g_hudMat[w] = g_hudMat[r];
				++w;
			}
		}
		g_hudMatN = w;
		HudMatRebuildHot();
	}
	if (g_hudMatN >= kHudMatMax) {
		static int s_fullLog = 3;
		if (s_fullLog > 0) {
			--s_fullLog;
			Log("teamhud mat cache full, skip %s", mat);
		}
		return -1;
	}
	// Spread CreateNewTextureID across frames — do NOT permanently miss (breaks mod icons).
	if (g_hudMatCreatesThisPaint >= kHudMatCreateBudgetPerPaint)
		return -1;

	if (g_hudMatCreateTotal >= kHudMatCreateLifeMax) {
		static int s_capLog = 8;
		if (s_capLog > 0) {
			--s_capLog;
			Log("teamhud mat create life-cap, keep existing IDs and skip %s", mat);
		}
		// Never repoint a live texture ID at another material. Cache this fallback
		// until the next soft flush so Paint does not retry filesystem work every frame.
		HudMatCache& c = g_hudMat[g_hudMatN++];
		strncpy(c.name, mat, 71);
		c.name[71] = 0;
		c.id = -1;
		c.tw = 0;
		c.th = 0;
		c.probeMisses = 0;
		c.retry = false;
		c.rebind = false;
		HudMatIndexOne(g_hudMatN - 1);
		return -1;
	}

	char vmt[96]{};
	snprintf(vmt, sizeof(vmt), "materials/%s.vmt", mat);
	if (!DlcGameFileExists(vmt)) {
		static int s_missLog = 8;
		if (s_missLog > 0) {
			--s_missLog;
			Log("teamhud mat miss %s", mat);
		}
		HudMatCache& c = g_hudMat[g_hudMatN++];
		strncpy(c.name, mat, 71);
		c.name[71] = 0;
		c.id = -1;
		c.tw = 0;
		c.th = 0;
		c.probeMisses = 0;
		c.retry = false;
		c.rebind = false;
		HudMatIndexOne(g_hudMatN - 1);
		return -1;
	}

	int id = -1;
	int tw = 0, th = 0;
	using CreateIdFn = int(__thiscall*)(void*, bool);
	using SetFileFn = void(__thiscall*)(void*, int, const char*, int, bool);
	auto createId = (CreateIdFn)VGet(g_surf, kVmtSurfCreateNewTextureID);
	auto setFile = (SetFileFn)VGet(g_surf, kVmtSurfDrawSetTextureFile);
	if (createId && setFile && IsExec((void*)createId) && IsExec((void*)setFile)) {
		__try {
			const int created = createId(g_surf, false);
			if (created >= 0) {
				// The engine allocated this ID even if the following bind faults.
				// Charge both budgets immediately so SEH cannot bypass the life cap.
				++g_hudMatCreatesThisPaint;
				++g_hudMatCreateTotal;
				setFile(g_surf, created, mat, 0, false);
				id = created;
			}
		} __except (EXCEPTION_EXECUTE_HANDLER) {
			++g_surfTextureCreateFaults;
			id = -1;
		}
	}
	if (id >= 0)
		SurfHudMatQuerySize(id, &tw, &th);
	HudMatCache& c = g_hudMat[g_hudMatN++];
	strncpy(c.name, mat, 71);
	c.name[71] = 0;
	c.id = id;
	c.tw = tw;
	c.th = th;
	c.probeMisses = 0;
	c.retry = false;
	c.rebind = false;
	HudMatIndexOne(g_hudMatN - 1);
	return id;
}

bool SurfHudMatSize(int id, int* tw, int* th) {
	if (id < 0 || !tw || !th) return false;
	const int hot = g_hudMatIdHot[(unsigned)id & (kHudMatMax - 1)] - 1;
	if (hot >= 0 && hot < g_hudMatN && g_hudMat[hot].id == id
		&& g_hudMat[hot].tw > 0 && g_hudMat[hot].th > 0) {
		*tw = g_hudMat[hot].tw;
		*th = g_hudMat[hot].th;
		return true;
	}
	for (int i = 0; i < g_hudMatN; ++i) {
		if (g_hudMat[i].id == id && g_hudMat[i].tw > 0 && g_hudMat[i].th > 0) {
			g_hudMatIdHot[(unsigned)id & (kHudMatMax - 1)] = i + 1;
			*tw = g_hudMat[i].tw;
			*th = g_hudMat[i].th;
			return true;
		}
	}
	return SurfTryTextureSize(id, tw, th);
}
void SurfDrawArc(int cx, int cy, int r, float a0, float a1, int segs, int rr, int gg, int bb, int aa) {
	if (r < 4 || segs < 3) return;
	if (segs > 32) segs = 32;
	SurfColor(rr, gg, bb, aa);
	float step = (a1 - a0) / (float)segs;
	int px = cx + (int)(cosf(a0) * r + 0.5f);
	int py = cy + (int)(sinf(a0) * r + 0.5f);
	for (int i = 1; i <= segs; ++i) {
		const float a = a0 + step * (float)i;
		const int nx = cx + (int)(cosf(a) * r + 0.5f);
		const int ny = cy + (int)(sinf(a) * r + 0.5f);
		SurfLine(px, py, nx, ny);
		px = nx;
		py = ny;
	}
}

// Phase F wave 3 (Surf tex xhair, HudMat ops, menu wrap, color swatch).
#include "menu/shell/skeeto_menu_layout.h"
#include "shared/skeeto_tex_xhair.h"
#include "view/skeeto_xhair_style.h"
#include "view/skeeto_xhair_surface.h"
#include "view/skeeto_tps_aim.h"
#include <atomic>

extern std::atomic_bool g_run;
extern void* g_engine;
extern bool g_hudPostMissionQuiet;
extern std::atomic_bool g_xhairHideScene;
extern XhairSettings g_xhairSettings;
extern char g_gameL4d2Dir[];
extern DWORD g_texXhairCreateRetryAt;
extern int g_texXhairCreateFailures;

bool SkeetoXhairSuppressed();

char g_texXhairList[kTexXhairMax][80]{};
int g_texXhairCount = 0;
static bool g_texXhairListScanned = false;
DWORD g_texXhairMissingUntil = 0;
char g_texXhairMissingMat[80]{};

static constexpr int kTexXhairCreateFailureMax = 6;

static bool TexXhairMissingLatched(const char* mat) {
	if (!mat || !mat[0] || !g_texXhairMissingMat[0] || !g_texXhairMissingUntil)
		return false;
	if (_stricmp(g_texXhairMissingMat, mat)) return false;
	return (LONG)(GetTickCount() - g_texXhairMissingUntil) < 0;
}

static void TexXhairRememberMissing(const char* mat) {
	const bool same = mat && g_texXhairMissingMat[0] && !_stricmp(g_texXhairMissingMat, mat);
	if (!same && mat && mat[0]) {
		strncpy(g_texXhairMissingMat, mat, sizeof(g_texXhairMissingMat) - 1);
		g_texXhairMissingMat[sizeof(g_texXhairMissingMat) - 1] = 0;
		Log("xhairTex no GAME vmt for %s", g_texXhairMissingMat);
	}
	g_texXhairMissingUntil = GetTickCount() + 30000u;
}

static void TexXhairAdd(const char* mat) {
	if (!mat || !mat[0] || TexXhairIsVanillaTest(mat)) return;
	if (g_texXhairCount >= kTexXhairMax) {
		static bool s_cap = false;
		if (!s_cap) {
			s_cap = true;
			Log("xhairTex list capped at %d", kTexXhairMax);
		}
		return;
	}
	for (int i = 0; i < g_texXhairCount; ++i) {
		if (_stricmp(g_texXhairList[i], mat) == 0)
			return;
	}
	strncpy(g_texXhairList[g_texXhairCount], mat, 79);
	g_texXhairList[g_texXhairCount][79] = 0;
	++g_texXhairCount;
}

static void TexXhairAddVmtFile(const char* filename, void*) {
	if (!filename || !filename[0]) return;
	const size_t n = strlen(filename);
	if (n < 5 || _stricmp(filename + n - 4, ".vmt") != 0) return;
	char stem[64]{};
	const size_t stemLen = n - 4;
	if (stemLen >= sizeof(stem)) return;
	memcpy(stem, filename, stemLen);
	stem[stemLen] = 0;
	char mat[80]{};
	snprintf(mat, sizeof(mat), "skeeto/xhair/%s", stem);
	TexXhairAdd(mat);
}

void TexXhairRefreshList() {
	g_texXhairListScanned = true;
	g_texXhairMissingUntil = 0;
	g_texXhairMissingMat[0] = 0;
	g_texXhairCount = 0;
	if (g_gameL4d2Dir[0]) {
		char pat[MAX_PATH]{};
		snprintf(pat, sizeof(pat), "%s\\materials\\skeeto\\xhair\\*.vmt", g_gameL4d2Dir);
		WIN32_FIND_DATAA fd{};
		HANDLE h = FindFirstFileA(pat, &fd);
		if (h != INVALID_HANDLE_VALUE) {
			do {
				if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
				TexXhairAddVmtFile(fd.cFileName, nullptr);
			} while (FindNextFileA(h, &fd));
			FindClose(h);
		}
	}
	DlcForEachGameGlob("materials/skeeto/xhair/*.vmt", &TexXhairAddVmtFile, nullptr);
	static const char* kWorkshop[] = {
		"vgui/crosshair",
		"vgui/hud/crosshair",
	};
	for (const char* m : kWorkshop) {
		char vmt[96]{};
		snprintf(vmt, sizeof(vmt), "materials/%s.vmt", m);
		if (DlcGameFileExists(vmt))
			TexXhairAdd(m);
	}
	Log("xhairTex list n=%d", g_texXhairCount);
}

int TexXhairIndexOf(const char* mat) {
	if (!mat || !mat[0]) return -1;
	for (int i = 0; i < g_texXhairCount; ++i) {
		if (_stricmp(g_texXhairList[i], mat) == 0)
			return i;
	}
	return -1;
}

const char* TexXhairPickCurrent() {
	if (g_texXhairCount <= 0 && !g_texXhairListScanned)
		TexXhairRefreshList();
	if (g_texXhairCount <= 0) return nullptr;
	int idx = TexXhairIndexOf(g_xhairSettings.textureMaterial);
	if (idx < 0) idx = 0;
	strncpy(g_xhairSettings.textureMaterial, g_texXhairList[idx], sizeof(g_xhairSettings.textureMaterial) - 1);
	g_xhairSettings.textureMaterial[sizeof(g_xhairSettings.textureMaterial) - 1] = 0;
	TexXhairApplyCurrent();
	return g_xhairSettings.textureMaterial;
}

void SurfColorSwatch(int x, int y, int w, int h, COLORREF fill) {
	if (w < 4 || h < 4) return;
	SurfColor(220, 220, 220, 255);
	SurfFill(x - 1, y - 1, x + w + 1, y + h + 1);
	SurfColor(GetRValue(fill), GetGValue(fill), GetBValue(fill), 255);
	SurfFill(x, y, x + w, y + h);
}
static bool SurfEnsureTexXhair() {
	if (!MenuEnsureSurf()) return false;
	const char* mat = g_xhairSettings.textureMaterial[0] ? g_xhairSettings.textureMaterial : TexXhairPickCurrent();
	if (mat && TexXhairIsVanillaTest(mat)) {
		g_xhairSettings.textureMaterial[0] = 0;
		mat = TexXhairPickCurrent();
	}
	if (!mat || !mat[0]) {
		mat = TexXhairPickCurrent();
		if (!mat) return false;
	}
	if (g_texXhairBound[0] && _stricmp(g_texXhairBound, mat))
		g_texXhairRecoveryCount = 0;
	if (g_texXhairRecoveryBlockedMat[0]) {
		if (!_stricmp(g_texXhairRecoveryBlockedMat, mat))
			return false;
		g_texXhairRecoveryBlockedMat[0] = 0;
		g_texXhairRecoveryCount = 0;
	}
	if (g_texXhairId >= 0 && _stricmp(g_texXhairBound, mat) == 0) {
		const DWORD now = GetTickCount();
		if (g_texXhairProbeAt && (LONG)(now - g_texXhairProbeAt) < 0)
			return true;
		g_texXhairProbeAt = now + 1000u;
		int tw = 0, th = 0;
		const bool healthy = SurfTryTextureSize(g_texXhairId, &tw, &th)
			&& (g_texXhairW <= 0 || g_texXhairH <= 0
				|| (tw == g_texXhairW && th == g_texXhairH));
		if (healthy) {
			g_texXhairProbeMisses = 0;
			if (g_texXhairW <= 0 || g_texXhairH <= 0) {
				g_texXhairW = tw;
				g_texXhairH = th;
			}
			return true;
		}
		if (++g_texXhairProbeMisses < 2)
			return true;
		if (g_texXhairRecoveryCount >= kTexXhairRecoveryMax) {
			// Repeated query-only failures are not sufficient reason to leak texture
			// IDs forever. Keep drawing the last ID and disable this soft canary;
			// an actual draw exception still takes the fail-closed path below.
			g_texXhairW = g_texXhairH = 0;
			g_texXhairProbeMisses = 0;
			g_texXhairProbeAt = 0;
			return true;
		}
		SurfTextureFaulted(g_texXhairId);
	}
	const DWORD createNow = GetTickCount();
	if (g_texXhairCreateRetryAt && (LONG)(createNow - g_texXhairCreateRetryAt) < 0)
		return false;
	if (TexXhairMissingLatched(mat))
		return false;

	using CreateIdFn = int(__thiscall*)(void*, bool);
	using SetFileFn = void(__thiscall*)(void*, int, const char*, int, bool);
	using GetSizeFn = void(__thiscall*)(void*, int, int*, int*);
	auto createId = (CreateIdFn)VGet(g_surf, kVmtSurfCreateNewTextureID);
	auto setFile = (SetFileFn)VGet(g_surf, kVmtSurfDrawSetTextureFile);
	auto getSize = (GetSizeFn)VGet(g_surf, kVmtSurfDrawGetTextureSize);
	if (!createId || !setFile || !IsExec((void*)createId) || !IsExec((void*)setFile)) {
		Log("xhairTex missing CreateNewTextureID/DrawSetTextureFile");
		return false;
	}

	char vmt[96]{};
	snprintf(vmt, sizeof(vmt), "materials/%s.vmt", mat);
	if (!DlcGameFileExists(vmt)) {
		const char* picked = TexXhairPickCurrent();
		if (picked && _stricmp(picked, mat)) {
			mat = picked;
			if (TexXhairMissingLatched(mat))
				return false;
			snprintf(vmt, sizeof(vmt), "materials/%s.vmt", mat);
			if (!DlcGameFileExists(vmt)) {
				TexXhairRememberMissing(mat);
				return false;
			}
		} else {
			TexXhairRememberMissing(mat);
			return false;
		}
	}

	int id = -1;
	__try {
		id = createId(g_surf, false);
		if (id >= 0)
			setFile(g_surf, id, mat, 0, false);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		++g_surfTextureCreateFaults;
		id = -1;
	}
	if (id < 0) {
		++g_texXhairCreateFailures;
		if (g_texXhairCreateFailures >= kTexXhairCreateFailureMax) {
			strncpy(g_texXhairRecoveryBlockedMat, mat,
				sizeof(g_texXhairRecoveryBlockedMat) - 1);
			g_texXhairRecoveryBlockedMat[sizeof(g_texXhairRecoveryBlockedMat) - 1] = 0;
		}
		const DWORD retryGap = g_texXhairCreateFailures <= 1 ? 1000u
			: (g_texXhairCreateFailures <= 3 ? 5000u : 30000u);
		g_texXhairCreateRetryAt = createNow + retryGap;
		Log("xhairTex CreateNewTextureID=%d", id);
		return false;
	}

	int tw = 0, th = 0;
	if (getSize && IsExec((void*)getSize))
		SurfTryTextureSize(id, &tw, &th);

	g_texXhairId = id;
	g_texXhairW = tw;
	g_texXhairH = th;
	g_texXhairProbeMisses = 0;
	g_texXhairProbeAt = GetTickCount() + 1000u;
	g_texXhairCreateRetryAt = 0;
	g_texXhairCreateFailures = 0;
	strncpy(g_texXhairBound, mat, sizeof(g_texXhairBound) - 1);
	g_texXhairBound[sizeof(g_texXhairBound) - 1] = 0;
	if (_stricmp(g_xhairSettings.textureMaterial, mat) != 0) {
		strncpy(g_xhairSettings.textureMaterial, mat, sizeof(g_xhairSettings.textureMaterial) - 1);
		g_xhairSettings.textureMaterial[sizeof(g_xhairSettings.textureMaterial) - 1] = 0;
	}
	Log("xhairTex id=%d mat=%s vtf=%dx%d draw=%d", id, mat, tw, th, g_xhairSettings.textureSize);
	return true;
}
int SurfWrapDesign(int designY, COLORREF rgb, const wchar_t* text, int afterPad) {
	if (!text || !text[0]) return designY;
	if (g_uiFont >= 24 && afterPad > 4) afterPad = 4;
	const int x0 = MenuSx(14);
	const int rightPad = g_uiOutline ? 26 : 22;
	int maxW = MenuSx(MenuFrameDesignW() - rightPad) - x0;
	if (maxW < 80) maxW = 80;
	int indentN = 0;
	while (text[indentN] == L' ' && indentN < 8)
		++indentN;
	int y = MenuSy(designY);
	const int lineH = (g_menuFontTall > 0 ? g_menuFontTall : 18) + 4;
	const int track = SurfMenuTrackPx();
	int spaceW = SurfGlyphAdvance(g_menuFont, L' ');
	if (spaceW < 1) spaceW = 8;
	const int indentW = indentN * spaceW;
	wchar_t line[256]{};
	int n = 0;
	int curW = 0;
	auto emit = [&]() {
		if (n <= 0) return;
		line[n] = 0;
		if (g_menuLayoutDry)
			MenuNoteTextDesign(14, line);
		else
			SurfText(x0, y, rgb, line);
		y += lineH;
		n = 0;
		curW = 0;
	};
	auto startCont = [&]() {
		n = 0;
		curW = 0;
		if (indentN <= 0) return;
		for (int i = 0; i < indentN && i < 250; ++i)
			line[n++] = L' ';
		curW = indentW;
	};
	for (const wchar_t* p = text; *p; ++p) {
		if (n >= 250) {
			emit();
			startCont();
		}
		const int glyph = SurfGlyphAdvance(g_menuFont, *p);
		const int extra = (n > 0) ? track : 0;
		if (n > indentN && curW + extra + glyph > maxW) {
			emit();
			startCont();
		}
		const int extra2 = (n > 0) ? track : 0;
		line[n++] = *p;
		curW += extra2 + glyph;
	}
	emit();
	if (afterPad < 0) afterPad = 0;
	const int outY = (int)((y - g_menuOy) / (g_menuScale > 0.01f ? g_menuScale : 1.f) + 0.5f) + afterPad;
	MenuNoteBottom(outY);
	return outY;
}
void HudMatRebuildHot() {
	memset(g_hudMatNameHot, 0, sizeof(g_hudMatNameHot));
	memset(g_hudMatIdHot, 0, sizeof(g_hudMatIdHot));
	for (int i = 0; i < g_hudMatN; ++i) HudMatIndexOne(i);
}
void HudMatOnLevelInit() {
	// Renew soft-invalidation budget each map. Stale IDs after materialsystem rebuild
	// must re-DrawSetTextureFile; never keep a known-suspect handle for Paint.
	g_hudMatInvalidations = 0;
	int w = 0;
	for (int r = 0; r < g_hudMatN; ++r) {
		HudMatCache& e = g_hudMat[r];
		if (e.id < 0) {
			if (!e.retry) continue; // permanent miss — drop
		} else {
			e.rebind = true;
			e.tw = 0;
			e.th = 0;
			e.probeMisses = 0;
		}
		if (w != r) g_hudMat[w] = e;
		++w;
	}
	g_hudMatN = w;
	HudMatRebuildHot();
}



void SurfHudMatHealthTick() {
	if (!g_surf || g_hudMatN <= 0) return;
	const DWORD now = GetTickCount();
	if (g_hudMatHealthAt && (LONG)(now - g_hudMatHealthAt) < 0)
		return;
	g_hudMatHealthAt = now + 250u;
	for (int checked = 0; checked < g_hudMatN; ++checked) {
		if (g_hudMatHealthCursor >= g_hudMatN)
			g_hudMatHealthCursor = 0;
		const int at = g_hudMatHealthCursor++;
		HudMatCache& c = g_hudMat[at];
		if (c.id < 0 || c.tw <= 0 || c.th <= 0 || c.probeMisses == 0xFFu) continue;
		int tw = 0, th = 0;
		if (SurfTryTextureSize(c.id, &tw, &th) && tw == c.tw && th == c.th) {
			c.probeMisses = 0;
			return;
		}
		if (++c.probeMisses < 2)
			return;
		if (g_hudMatCreateTotal >= kHudMatCreateLifeMax
			|| g_hudMatInvalidations >= kHudMatSoftInvalidationLifeMax) {
			// Fail closed: never keep a known-suspect id for Paint. Crashpad may kill
			// on first-chance AV before SurfDrawTexturedUv's __try can retire it.
			const int staleId = c.id;
			char staleName[72]{};
			strncpy(staleName, c.name, sizeof(staleName) - 1);
			c.id = -1;
			c.tw = 0;
			c.th = 0;
			c.probeMisses = 0xFFu;
			c.retry = false;
			c.rebind = false;
			HudMatRebuildHot();
			Log("hud texture retired id=%d mat=%s (soft-cap)", staleId, staleName);
			return;
		}
		const int staleId = c.id;
		char staleName[72]{};
		strncpy(staleName, c.name, sizeof(staleName) - 1);
		HudMatInvalidateAt(at, true);
		Log("hud texture soft-invalidated id=%d mat=%s", staleId, staleName);
		return;
	}
}
void SurfDrawTexXhair() {
	if (!g_xhairSettings.textureEnabled) return;
	if (SkeetoXhairSuppressed()) return;
	// In third person the texture crosshair sits at the screen centre, which is no longer the aim point:
	// the third-person marker owns that role, so only one aim point is ever on screen.
	if (g_xhairSettings.thirdPersonEnabled && XhairThirdPersonActive()) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!g_engine || !EngInGame()) return;
	if (g_xhairHideScene.load(std::memory_order_relaxed)) return;
	if (EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	if (!SurfEnsureTexXhair()) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	if (g_xhairSettings.textureFullscreen) {
		SurfColor(255, 255, 255, 255);
		SurfDrawTextured(0, 0, sw, sh, g_texXhairId);
		return;
	}
	int box = g_xhairSettings.textureSize;
	if (box < kTexXhairSizeMin) box = kTexXhairSizeMin;
	if (box > kTexXhairSizeMax) box = kTexXhairSizeMax;
	const int cap = (sw < sh) ? sw : sh;
	if (box > cap) box = cap;
	const int x0 = sw / 2 - box / 2;
	const int y0 = sh / 2 - box / 2;
	SurfColor(255, 255, 255, 255);
	SurfDrawTextured(x0, y0, x0 + box, y0 + box, g_texXhairId);
}
void SurfDrawHudXhair() {
	if (!g_xhairSettings.enabled) return;
	if (SkeetoXhairSuppressed()) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame()) return;
	if (g_xhairHideScene.load(std::memory_order_relaxed)) return;
	if (EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 80 || sh < 80) return;
	XhairSurfacePaint(sw, sh);
}
