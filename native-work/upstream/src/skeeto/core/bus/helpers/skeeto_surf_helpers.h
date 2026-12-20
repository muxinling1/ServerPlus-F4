#pragma once
// Narrow cross-TU Surface / screen helpers (defs in skeeto_surf_helpers.cpp).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

constexpr int kPaintUiPanels = (1 << 0);
constexpr int kVmtSurfCreateFont = 63;
constexpr int kVmtSurfSetFontGlyphSet = 64;
constexpr int kVmtSurfDrawSetColor = 11;
constexpr int kVmtSurfDrawFilledRect = 12;
constexpr int kVmtSurfDrawOutlinedRect = 14;
constexpr int kVmtSurfDrawLine = 15;
constexpr int kVmtSurfDrawSetTextFont = 17;
constexpr int kVmtSurfDrawSetTextColor = 19;
constexpr int kVmtSurfDrawSetTextPos = 20;
constexpr int kVmtSurfDrawPrintText = 22;
constexpr int kVmtSurfDrawSetTextureFile = 27;
constexpr int kVmtSurfDrawSetTextureRGBA = 28;
constexpr int kVmtSurfDrawSetTexture = 29;
constexpr int kVmtSurfDrawGetTextureSize = 30;
constexpr int kVmtSurfDrawTexturedRect = 31;
constexpr int kVmtSurfDrawTexturedSubRect = 98;
constexpr int kVmtSurfDrawSetTextureRGBAEx = 116;
constexpr int kVmtSurfDrawSetTextureMaterial = 158;
constexpr int kVmtSurfIsTextureIDValid = 32;
constexpr int kVmtSurfCreateNewTextureID = 34;
constexpr int kVmtSurfGetScreenSize = 35;
constexpr int kVmtSurfGetFontTall = 66;
constexpr int kVmtSurfGetTextSize = 72;

// Borrowed by native VGUI consumers on the Paint thread.
extern void* g_surf;

bool MenuEnsureSurf();
bool SurfGetScreenSize(int* w, int* h);
void SurfColor(int r, int g, int b, int a);
void SurfLine(int x0, int y0, int x1, int y1);
void SurfFill(int x0, int y0, int x1, int y1);
void SurfText(int x, int y, COLORREF rgb, const wchar_t* text);
void SurfTextAt(unsigned long font, int x, int y, COLORREF rgb, const wchar_t* text);
int SurfTextW(const wchar_t* text);
int SurfTextWFont(unsigned long font, const wchar_t* text);
void SurfEnsureFont(int tall);
void SurfEnsureHudFont();
void SurfEnsureHudSubFont();
void SurfDrawColorInvalidate();
void SurfFillFlush();
struct SurfRgbaTextureFactory {
	using CreateId = int(__thiscall*)(void*, bool);
	CreateId create = nullptr;
	void* surface = nullptr;
};
// The caller has already acquired a live Surface on the Paint thread.
SurfRgbaTextureFactory SurfFindRgbaTextureFactory();
void __declspec(noinline) SurfSetTextureRGBA(int id, const unsigned char* rgba, int wide, int tall, int hwFilter);
bool LocalPlayWorldToScreen(const float* world, float* sx, float* sy, int sw, int sh);
int SurfMenuTrackPx();
int SurfGlyphAdvance(unsigned long font, wchar_t ch);
int SurfWrapDesign(int designY, COLORREF rgb, const wchar_t* text, int afterPad = 6);
void SurfColorSwatch(int x, int y, int w, int h, COLORREF fill);
void SurfDrawTexXhair();
void SurfHudMatHealthTick();
void SurfEnsureDmgCritFont();
void SurfEnsureDmgFont();
void SurfEnsureFriendlyFireDmgFont();
unsigned long SurfMakeGameFontRaw(int tall, int weight, int flags, const char* face = nullptr);
bool SurfTryTextureSize(int id, int* tw, int* th);
bool SurfSetTextureBGRX(int id, const unsigned char* bgrx, int wide, int tall);
void SurfTextureFaulted(int id, bool immediate = false);
void SurfClearTexture();
bool SurfApplyGlyphFace(void* surf,
	bool(__thiscall* glyph)(void*, unsigned long, const char*, int, int, int, int, int, int, int),
	unsigned long font, int tall, int weight, int flags, const char* face = nullptr);
extern bool g_sktUiFontsHold;
extern DWORD g_sktUiReloadNoticeUntil;

// HUD layout (defs in client_runtime).
int HudClampScale(int s);
int HudScalePx(int base, int scalePct);
void ClampHudAbsCoord(bool abs, int* ox, int* oy, int oxLo, int oxHi);
void HudPlacePanel(int sw, int sh, int pw, int ph, int align, int ox, int oy, int* x, int* y);
void HudFinalizePos(bool* abs, int* ox, int* oy, int align, int sw, int sh, int pw, int ph, int* x, int* y);


struct SurfPaintDrawingScope {
	SurfPaintDrawingScope* previous;
	bool active = false;
	bool ready = false;
	bool owned = false;
	SurfPaintDrawingScope();
	~SurfPaintDrawingScope();
	bool Touch();
	void Suspend();
};
extern thread_local SurfPaintDrawingScope* g_surfPaintDrawingScope;

struct SurfScreenPaintCacheScope {
	SurfScreenPaintCacheScope();
	~SurfScreenPaintCacheScope();
private:
	bool prevActive;
	bool prevKnown;
	int prevW;
	int prevH;
};

void HudRefreshResolutionScale();
int HudScalePxPanel(int base, int scalePct, bool panelResScale);
void SurfOutline(int x0, int y0, int x1, int y1);
void SurfDrawTextured(int x0, int y0, int x1, int y1, int id);
bool SurfDrawTexturedUv(int x0, int y0, int x1, int y1, int id, float s0, float t0, float s1, float t1);
void SurfDrawArc(int cx, int cy, int r, float a0, float a1, int segs, int rr, int gg, int bb, int aa);
int SurfHudMat(const char* mat);
bool SurfHudMatSize(int id, int* tw, int* th);
unsigned long SurfAcquireWorldNamesFont(int tall, int* linePx);

// Paint-thread drawing lease. It shares the outer Paint drawing scope when present.
struct SurfDrawingLease {
    bool owned = false;
    bool ready = false;
    SurfDrawingLease();
    ~SurfDrawingLease();
};
bool SurfEnsureDrawingFns();
void HudMatRebuildHot();
bool SurfUiFontsHeld();
int SurfUiFontEpoch();
unsigned long SurfCreateEscMenuFont(int tall, int weight);
constexpr int kSurfOwnedFontMinPx = 12;
constexpr int kSurfOwnedFontMaxPx = 192;

// Per-role fast lookup of an exact Surface font. A custom face must have static lifetime.
struct SurfOwnedHudFont {
	unsigned long handle = 0;
	int px = 0;
	int linePx = 0;
	int weight = 0;
	int flags = 0;
	int epoch = 0;
	const char* face = nullptr;
};
unsigned long SurfAcquireOwnedHudFont(SurfOwnedHudFont& slot, int tall, int weight, int flags, const char* face = nullptr);
unsigned long HudAcquireLayoutFont(int layoutPx, SurfOwnedHudFont& slot, int weight);

// Equal fixed font specifications share a handle across translation units.
template<int Px, int Weight, int Flags>
unsigned long SurfAcquireFixedFont() {
	static_assert(Px >= kSurfOwnedFontMinPx && Px <= kSurfOwnedFontMaxPx);
	static SurfOwnedHudFont font;
	return SurfAcquireOwnedHudFont(font, Px, Weight, Flags);
}

bool SurfResizeEscMenuFont(unsigned long font, int tall, int weight);
