#include "view/skeeto_xhair_surface.h"
#include "view/skeeto_xhair_style.h"
#include "view/skeeto_xhair_palette.h"
#include "hud/ammo/skeeto_overlay_window.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"

#include <gdiplus.h>

static int XhairPotSize(int win) {
	int pot = 32;
	while (pot < win)
		pot <<= 1;
	if (pot > 512)
		pot = 512;
	return pot;
}

static int g_hudXhairId = -1;
// At most one ID for each supported POT size. Returning to an old size reuses
// its ID; no unproven texture-delete or resize ABI is needed.
static int g_hudXhairIds[5] = {-1, -1, -1, -1, -1}; // 32 .. 512
static int g_hudXhairWin = 0;
static int g_hudXhairSig = 0;
static int g_hudXhairDrawH = 0;
static float g_hudXhairUv = 1.f;
static bool g_hudXhairOk = false;
static bool g_hudXhairAttempted = false;
static bool g_hudXhairLoggedFail = false;
static constexpr int kHudXhairCanvas = 512;

static void XhairDrawHudFallback(int cx, int cy) {
	const XhairTune& t = XhairT();
	int a = (t.alpha * 255) / 100;
	if (a < 16) a = 16;
	if (a > 255) a = 255;
	const COLORREF rgb = kXhairColorRgb[(t.color >= 0 && t.color < kXhairColorCount) ? t.color : 2];
	int length = (int)(XhairScaleF(t.length, 1.f) + 0.5f);
	int gap = (t.gap <= 0) ? 0 : (int)(XhairScaleF(t.gap, 0.f) + 0.5f);
	int thick = (int)(XhairScaleF(t.thick, 1.f) + 0.5f);
	int outline = (t.outline <= 0) ? 0 : (int)(XhairScaleF(t.outline, 1.f) + 0.5f);
	int dot = (t.dot <= 0) ? 0 : (int)(XhairScaleF(t.dot, 1.f) + 0.5f);
	if (length < 1) length = 1;
	if (thick < 1) thick = 1;
	const int ht = thick / 2;
	auto arm = [&](int x0, int y0, int x1, int y1) {
		if (x1 < x0) { int tmp = x0; x0 = x1; x1 = tmp; }
		if (y1 < y0) { int tmp = y0; y0 = y1; y1 = tmp; }
		if (x1 <= x0) x1 = x0 + 1;
		if (y1 <= y0) y1 = y0 + 1;
		if (outline > 0) {
			SurfColor(0, 0, 0, a);
			SurfFill(x0 - outline, y0 - outline, x1 + outline, y1 + outline);
		}
		SurfColor(GetRValue(rgb), GetGValue(rgb), GetBValue(rgb), a);
		SurfFill(x0, y0, x1, y1);
	};
	arm(cx + gap, cy - ht, cx + gap + length, cy - ht + thick);
	arm(cx - gap - length, cy - ht, cx - gap, cy - ht + thick);
	arm(cx - ht, cy + gap, cx - ht + thick, cy + gap + length);
	arm(cx - ht, cy - gap - length, cx - ht + thick, cy - gap);
	if (dot > 0) {
		if (outline > 0) {
			SurfColor(0, 0, 0, a);
			SurfFill(cx - dot / 2 - outline, cy - dot / 2 - outline,
				cx - dot / 2 + dot + outline, cy - dot / 2 + dot + outline);
		}
		SurfColor(GetRValue(rgb), GetGValue(rgb), GetBValue(rgb), a);
		SurfFill(cx - dot / 2, cy - dot / 2, cx - dot / 2 + dot, cy - dot / 2 + dot);
	}
}

static bool __declspec(noinline) XhairBakeHudTexture() {
	const int win = XhairWantWin();
	if (win < 32)
		return false;
	XhairGdiplusInit();
	if (!XhairGdiplusReady() || !MenuEnsureSurf())
		return false;

	const auto factory = SurfFindRgbaTextureFactory();
	if (!factory.create) {
		if (!g_hudXhairLoggedFail) {
			g_hudXhairLoggedFail = true;
			Log("xhairHUD missing CreateNewTextureID");
		}
		return false;
	}

	// Same logical size as the old overlay window. 2x supersample + bilinear
	// downsample keeps GDI+ AA on circles/triangles without a Win32 HWND.
	int ss = 2;
	int content = win * ss;
	if (content > kHudXhairCanvas) {
		ss = 1;
		content = win;
		if (content > kHudXhairCanvas)
			content = kHudXhairCanvas;
	}
	const int pot = XhairPotSize(content);
	static unsigned char s_rgba[512 * 512 * 4];
	int maxA = 0;
	{
	XhairGdiBorrow borrow;
	if (!borrow.live) return false;
	Gdiplus::Bitmap bmp(pot, pot, PixelFormat32bppPARGB);
	if (bmp.GetLastStatus() != Gdiplus::Ok)
		return false;
	Gdiplus::Graphics gfx(&bmp);
	if (gfx.GetLastStatus() != Gdiplus::Ok)
		return false;
	gfx.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
	gfx.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
	gfx.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
	gfx.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
	gfx.Clear(Gdiplus::Color(0, 0, 0, 0));
	if (ss != 1)
		gfx.ScaleTransform((Gdiplus::REAL)ss, (Gdiplus::REAL)ss);
	XhairDrawAll(gfx, (float)win * 0.5f, (float)win * 0.5f);

	Gdiplus::BitmapData bd{};
	Gdiplus::Rect lockRc(0, 0, pot, pot);
	if (bmp.LockBits(&lockRc, Gdiplus::ImageLockModeRead, PixelFormat32bppPARGB, &bd) != Gdiplus::Ok)
		return false;

	for (int y = 0; y < pot; ++y) {
		const unsigned char* src = (const unsigned char*)bd.Scan0 + y * bd.Stride;
		unsigned char* dst = s_rgba + (size_t)y * (size_t)pot * 4u;
		for (int x = 0; x < pot; ++x) {
			const unsigned char b = src[x * 4 + 0];
			const unsigned char g = src[x * 4 + 1];
			const unsigned char r = src[x * 4 + 2];
			const unsigned char a = src[x * 4 + 3];
			if ((int)a > maxA) maxA = (int)a;
			if (a == 0) {
				dst[x * 4 + 0] = 0;
				dst[x * 4 + 1] = 0;
				dst[x * 4 + 2] = 0;
				dst[x * 4 + 3] = 0;
			} else {
				dst[x * 4 + 0] = (unsigned char)((r * 255) / a);
				dst[x * 4 + 1] = (unsigned char)((g * 255) / a);
				dst[x * 4 + 2] = (unsigned char)((b * 255) / a);
				dst[x * 4 + 3] = a;
			}
		}
	}
	bmp.UnlockBits(&bd);
	} // Bitmap/Graphics destruction precedes releasing the shared GDI+ borrow.
	if (maxA <= 0)
		return false;

	int textureSlot = 0;
	for (int size = 32; size < pot; size <<= 1) ++textureSlot;
	if (textureSlot < 0 || textureSlot >= 5) return false;
	if (g_hudXhairIds[textureSlot] < 0) {
		g_hudXhairIds[textureSlot] = factory.create(factory.surface, true);
	}
	g_hudXhairId = g_hudXhairIds[textureSlot];
	if (g_hudXhairId < 0) {
		if (!g_hudXhairLoggedFail) {
			g_hudXhairLoggedFail = true;
			Log("xhairHUD CreateNewTextureID=%d", g_hudXhairId);
		}
		return false;
	}
	SurfSetTextureRGBA(g_hudXhairId, s_rgba, pot, pot, ss > 1 ? 1 : 0);
	g_hudXhairWin = win;
	g_hudXhairUv = (float)content / (float)pot;
	static bool s_logged = false;
	if (!s_logged) {
		s_logged = true;
		Log("xhairHUD baked id=%d win=%d content=%d pot=%d ss=%d uv=%.3f maxA=%d sh=%d",
			g_hudXhairId, win, content, pot, ss, g_hudXhairUv, maxA, XhairDrawHeight());
	}
	return true;
}

void XhairSurfacePaint(int sw, int sh) {
	XhairSetDrawHeight(sh);
	const int win = XhairWantWin();
	const int sig = XhairStyleSig();

	// A failed bake falls back to cheap geometry until the user changes the
	// style/size or the resolution changes. Never retry GDI+ allocation per Paint.
	if (!g_hudXhairAttempted || g_hudXhairSig != sig || g_hudXhairDrawH != sh || g_hudXhairWin != win) {
		g_hudXhairOk = XhairBakeHudTexture();
		g_hudXhairAttempted = true;
		g_hudXhairSig = sig;
		g_hudXhairDrawH = sh;
		g_hudXhairWin = win;
	}
	if (g_hudXhairOk && g_hudXhairId >= 0 && g_hudXhairWin >= 32) {
		const int box = g_hudXhairWin;
		const int x0 = sw / 2 - box / 2;
		const int y0 = sh / 2 - box / 2;
		const float uv = (g_hudXhairUv > 0.05f && g_hudXhairUv <= 1.f) ? g_hudXhairUv : 1.f;
		SurfColor(255, 255, 255, 255);
		SurfDrawTexturedUv(x0, y0, x0 + box, y0 + box, g_hudXhairId, 0.f, 0.f, uv, uv);
		return;
	}
	XhairDrawHudFallback(sw / 2, sh / 2);
}

void XhairSurfaceInvalidate() {
	g_hudXhairOk = false;
	g_hudXhairAttempted = false;
}
