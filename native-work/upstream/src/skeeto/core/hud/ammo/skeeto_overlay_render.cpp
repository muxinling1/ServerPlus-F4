#include "hud/ammo/skeeto_overlay_render.h"

#include "settings/skeeto_overlay_hud_settings.h"

#include <gdiplus.h>
#include <cmath>
#include <cwchar>
#include <new>

COLORREF OverlayHudColor(int index) {
    static constexpr COLORREF colors[] = { RGB(250,252,255), RGB(80,220,255), RGB(255,200,65), RGB(125,245,165), RGB(230,150,255), RGB(255,115,105) };
    static_assert(_countof(colors) == kOverlayHudColorCount);
    return colors[index >= 0 && index < kOverlayHudColorCount ? index : 0];
}

bool HudLayerCalcBounds(const HudLayerSnapshot& frame, HudLayerKind kind, HudLayerBounds* out) {
	const int sw = frame.screenW, sh = frame.screenH;
	if (sw < 80 || sh < 80) return false;
	const bool ammo = kind == HudLayerKind::Ammo;
	const bool fire = kind == HudLayerKind::FireGate;
	const int offX = ammo ? frame.ammoOffX : fire ? frame.fireOffX : frame.reloadOffX;
	const int offY = ammo ? frame.ammoOffY : fire ? frame.fireOffY : frame.reloadOffY;
	const int radius = ammo ? frame.ammoRadius : fire ? frame.fireRadius : frame.reloadRadius;
	const int thick = ammo ? frame.ammoThick : fire ? 4 : frame.reloadThick;
	int ext = radius + thick / 2 + (ammo ? 8 : 10);
	if (ext > 520) ext = 520;
	int cx = sw / 2 + offX, cy = sh / 2 + offY;
	int left = cx - ext, top = cy - ext, right = cx + ext + 1, bottom = cy + ext + 1;
	if (left < 0) left = 0;
	if (top < 0) top = 0;
	if (right > sw) right = sw;
	if (bottom > sh) bottom = sh;
	if (right <= left || bottom <= top) return false;
	out->left = left; out->top = top;
	out->width = right - left; out->height = bottom - top;
	out->centerX = cx - left; out->centerY = cy - top;
	return out->width <= 1024 && out->height <= 1024;
}

static void HudLayerDrawArc(Gdiplus::Graphics& gfx, float cx, float cy, float radius,
	float startDeg, float sweepDeg, float thick, const Gdiplus::Color& color,
	Gdiplus::LineCap cap = Gdiplus::LineCapFlat) {
	if (radius <= 0.f || thick <= 0.f || sweepDeg <= 0.f) return;
	Gdiplus::Pen pen(color, thick);
	pen.SetStartCap(cap);
	pen.SetEndCap(cap);
	pen.SetLineJoin(Gdiplus::LineJoinRound);
	const float d = radius * 2.f;
	if (sweepDeg >= 359.9f) gfx.DrawEllipse(&pen, cx - radius, cy - radius, d, d);
	else gfx.DrawArc(&pen, cx - radius, cy - radius, d, d, startDeg, sweepDeg);
}

// The overlay UI thread is the sole owner of these cached GDI+ text resources.
static Gdiplus::FontFamily* g_hudLayerFontFamily = nullptr;
static Gdiplus::Font* g_hudLayerAmmoFont = nullptr;
static int g_hudLayerAmmoFontPx = 0;

static Gdiplus::FontFamily* HudLayerCreateFontFamily() {
	void* storage = ::operator new(sizeof(Gdiplus::FontFamily), std::nothrow);
	return storage ? ::new (storage) Gdiplus::FontFamily(L"Arial") : nullptr;
}

static Gdiplus::Font* HudLayerCreateAmmoFont(int px) {
	void* storage = ::operator new(sizeof(Gdiplus::Font), std::nothrow);
	return storage ? ::new (storage) Gdiplus::Font(g_hudLayerFontFamily, (float)px,
		Gdiplus::FontStyleBold, Gdiplus::UnitPixel) : nullptr;
}

void HudLayerReleaseFont() {
	if (g_hudLayerAmmoFont) {
		g_hudLayerAmmoFont->~Font();
		::operator delete(g_hudLayerAmmoFont);
		g_hudLayerAmmoFont = nullptr;
	}
	if (g_hudLayerFontFamily) {
		g_hudLayerFontFamily->~FontFamily();
		::operator delete(g_hudLayerFontFamily);
		g_hudLayerFontFamily = nullptr;
	}
	g_hudLayerAmmoFontPx = 0;
}

static void HudLayerDrawAmmo(Gdiplus::Graphics& gfx, const HudLayerSnapshot& frame,
	const HudLayerBounds& bounds) {
	const float cx = (float)(frame.screenW / 2 + frame.ammoOffX - bounds.left);
	const float cy = (float)(frame.screenH / 2 + frame.ammoOffY - bounds.top);
	const float radius = (float)frame.ammoRadius;
	const float half = (float)frame.ammoThick * 0.5f;
	const float toDeg = 57.2957795131f;
	const float start = frame.ammoA0 * toDeg;
	const float sweep = (frame.ammoA1 - frame.ammoA0) * toDeg;
	// Give the narrow arc a dark silhouette so it stays legible over bright scenes.
	HudLayerDrawArc(gfx, cx, cy, radius, start, sweep,
		(float)frame.ammoThick + 4.f, Gdiplus::Color(220, 5, 8, 12));
	HudLayerDrawArc(gfx, cx, cy, radius, start, sweep,
		(float)frame.ammoThick, Gdiplus::Color(225, 46, 56, 68));
	HudLayerDrawArc(gfx, cx, cy, radius - half, start, sweep, 1.15f,
		Gdiplus::Color(235, 198, 210, 224));
	HudLayerDrawArc(gfx, cx, cy, radius + half, start, sweep, 1.15f,
		Gdiplus::Color(235, 198, 210, 224));
	if (frame.ammoFrac > 0.001f) {
		const float fillStart = frame.ammoA1 - (frame.ammoA1 - frame.ammoA0) * frame.ammoFrac;
		HudLayerDrawArc(gfx, cx, cy, radius, fillStart * toDeg,
			(frame.ammoA1 - fillStart) * toDeg, (float)frame.ammoThick - 1.f,
			Gdiplus::Color(255, frame.ammoR, frame.ammoG, frame.ammoB), Gdiplus::LineCapRound);
	}
	const float tickAngle = (frame.ammoFrac > 0.001f
		? frame.ammoA1 - (frame.ammoA1 - frame.ammoA0) * frame.ammoFrac
		: frame.ammoA1);
	const float c = cosf(tickAngle), s = sinf(tickAngle);
    const float tip = radius - half - 2.f, base = radius + half + 3.f;
    const float wing = half * .65f + 1.f;
    Gdiplus::PointF pointer[4] = {
        {cx + c * tip, cy + s * tip},
        {cx + c * (radius + half) - s * wing, cy + s * (radius + half) + c * wing},
        {cx + c * base, cy + s * base},
        {cx + c * (radius + half) + s * wing, cy + s * (radius + half) - c * wing}
    };
    const COLORREF cursorRgb = OverlayHudColor(frame.cursorColor);
    Gdiplus::SolidBrush cursor(Gdiplus::Color(255, GetRValue(cursorRgb), GetGValue(cursorRgb), GetBValue(cursorRgb)));
    Gdiplus::Pen edge(Gdiplus::Color(255, 8, 12, 18), 1.2f);
    edge.SetLineJoin(Gdiplus::LineJoinRound);
    gfx.FillPolygon(&cursor, pointer, 4);
    gfx.DrawPolygon(&edge, pointer, 4);
	if (frame.ammoClip >= 0) {
		const int fontPx = radius < 30.f ? 9 : (int)(radius * 0.24f + 0.5f);
		if (!g_hudLayerAmmoFont || g_hudLayerAmmoFontPx != fontPx) {
			if (g_hudLayerAmmoFont) {
				g_hudLayerAmmoFont->~Font();
				::operator delete(g_hudLayerAmmoFont);
				g_hudLayerAmmoFont = nullptr;
			}
			if (!g_hudLayerFontFamily)
				g_hudLayerFontFamily = HudLayerCreateFontFamily();
			if (g_hudLayerFontFamily && g_hudLayerFontFamily->GetLastStatus() == Gdiplus::Ok) {
				g_hudLayerAmmoFont = HudLayerCreateAmmoFont(fontPx);
				g_hudLayerAmmoFontPx = g_hudLayerAmmoFont ? fontPx : 0;
			}
		}
		if (g_hudLayerAmmoFont && g_hudLayerAmmoFont->GetLastStatus() == Gdiplus::Ok) {
			wchar_t label[20]{};
			swprintf_s(label, L"%d/%d", frame.ammoClip, frame.ammoMaxClip);
			Gdiplus::StringFormat fmt;
			fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
			fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
			Gdiplus::RectF box(cx - radius * 0.7f, cy - radius * 0.38f,
				radius * 1.4f, radius * 0.76f);
			Gdiplus::SolidBrush shadow(Gdiplus::Color(255, 0, 0, 0));
			Gdiplus::SolidBrush ink(Gdiplus::Color(255, 250, 252, 255));
			Gdiplus::RectF shadowBox(box.X + 1.f, box.Y + 1.f, box.Width, box.Height);
			gfx.DrawString(label, -1, g_hudLayerAmmoFont, shadowBox, &fmt, &shadow);
			gfx.DrawString(label, -1, g_hudLayerAmmoFont, box, &fmt, &ink);
		}
	}
	if (frame.ammoPreview) {
		Gdiplus::Pen preview(Gdiplus::Color(170, 80, 230, 255), 1.4f);
		const float pr = radius + half + 7.f;
		gfx.DrawEllipse(&preview, cx - pr, cy - pr, pr * 2.f, pr * 2.f);
	}
}

static void HudLayerDrawBullet(Gdiplus::Graphics& gfx, float cx, float cy, int radius, int thick) {
	const int innerRadius = radius - thick / 2;
	if (innerRadius < 6) return;
	const float length = (float)innerRadius * 0.68f;
	const float halfBody = (float)innerRadius * 0.105f;
	const float tipLen = length * 0.30f;
	const float rimLen = length * 0.10f;
	const float halfRim = halfBody * 1.28f;
	const float axisX = -0.70710678f, axisY = -0.70710678f;
	const float sideX = -axisY, sideY = axisX;
	const float spacing = halfRim * 2.5f;
	Gdiplus::SolidBrush white(Gdiplus::Color(255, 250, 251, 255));
	Gdiplus::Pen caseBand(Gdiplus::Color(210, 34, 42, 52), (halfBody < 2.5f ? 1.0f : 1.35f));
	for (int i = -1; i <= 1; ++i) {
		const float ox = sideX * spacing * (float)i;
		const float oy = sideY * spacing * (float)i;
		const float x0 = -length * 0.5f;
		const float x1 = x0 + rimLen;
		const float x2 = length * 0.5f - tipLen;
		const float x3 = length * 0.5f;
		const float localX[9] = { x3, x2, x1, x1, x0, x0, x1, x1, x2 };
		const float localY[9] = { 0.f, halfBody, halfBody, halfRim, halfRim, -halfRim, -halfRim, -halfBody, -halfBody };
		Gdiplus::PointF shape[9]{};
		for (int p = 0; p < 9; ++p) {
			const float lx = localX[p], ly = localY[p];
			shape[p] = Gdiplus::PointF(cx + ox + lx * axisX - ly * axisY,
				cy + oy + lx * axisY + ly * axisX);
		}
		gfx.FillPolygon(&white, shape, 9);
        // A neck separator makes the projectile distinct from its brass case.
        gfx.DrawLine(&caseBand,
            cx + ox + x2 * axisX - halfBody * axisY, cy + oy + x2 * axisY + halfBody * axisX,
            cx + ox + x2 * axisX + halfBody * axisY, cy + oy + x2 * axisY - halfBody * axisX);
		const float bandX = x1 + rimLen * 0.7f;
		const float bandHalf = halfBody * 0.82f;
		gfx.DrawLine(&caseBand,
			cx + ox + bandX * axisX - bandHalf * axisY,
			cy + oy + bandX * axisY + bandHalf * axisX,
			cx + ox + bandX * axisX + bandHalf * axisY,
			cy + oy + bandX * axisY - bandHalf * axisX);
	}
}

static void HudLayerDrawReload(Gdiplus::Graphics& gfx, const HudLayerSnapshot& frame,
	const HudLayerBounds& bounds) {
	const float cx = (float)(frame.screenW / 2 + frame.reloadOffX - bounds.left);
	const float cy = (float)(frame.screenH / 2 + frame.reloadOffY - bounds.top);
	const float radius = (float)frame.reloadRadius;
	const float thick = (float)frame.reloadThick;
	const float start = -90.f;
    const COLORREF rgb = OverlayHudColor(frame.reloadColor);
    const Gdiplus::Color progress(255, GetRValue(rgb), GetGValue(rgb), GetBValue(rgb));
	HudLayerDrawArc(gfx, cx, cy, radius, 0.f, 360.f, thick + 4.f, Gdiplus::Color(220, 5, 8, 12));
	HudLayerDrawArc(gfx, cx, cy, radius, 0.f, 360.f, thick, Gdiplus::Color(225, 52, 60, 72));
	if (frame.reloadFrac >= 0.999f)
		HudLayerDrawArc(gfx, cx, cy, radius, 0.f, 360.f, thick - 1.f, progress);
	else if (frame.reloadFrac > 0.001f)
		HudLayerDrawArc(gfx, cx, cy, radius, start, 360.f * frame.reloadFrac, thick - 1.f,
			progress, Gdiplus::LineCapRound);
	HudLayerDrawBullet(gfx, cx, cy, frame.reloadRadius, frame.reloadThick);
	if (frame.reloadPreview) {
		Gdiplus::Pen preview(Gdiplus::Color(140, 200, 220, 255), 1.5f);
		const float pr = radius + 10.f;
		gfx.DrawEllipse(&preview, cx - pr, cy - pr, pr * 2.f, pr * 2.f);
	}
}

static void HudLayerDrawProgressDot(Gdiplus::Graphics& gfx, float cx, float cy, float radius,
    float angleDeg, float width, const Gdiplus::Color& color) {
    const float a = angleDeg * .01745329252f;
    const float x = cx + cosf(a) * radius, y = cy + sinf(a) * radius;
    const float r = width + 1.f;
    Gdiplus::SolidBrush edge(Gdiplus::Color(230, 5, 8, 12));
    Gdiplus::SolidBrush halo(Gdiplus::Color(95, color.GetR(), color.GetG(), color.GetB()));
    Gdiplus::SolidBrush ink(color), core(Gdiplus::Color(255, 250, 252, 255));
    gfx.FillEllipse(&edge, x-r-1.f,y-r-1.f,2.f*r+2.f,2.f*r+2.f);
    gfx.FillEllipse(&halo, x-r,y-r,2.f*r,2.f*r);
    gfx.FillEllipse(&ink, x-width,y-width,2.f*width,2.f*width);
    gfx.FillEllipse(&core, x-.8f,y-.8f,1.6f,1.6f);
}

static void HudLayerDrawFireGate(Gdiplus::Graphics& gfx, const HudLayerSnapshot& f, const HudLayerBounds& b) {
    const float cx = (float)b.centerX, cy = (float)b.centerY, r = (float)f.fireRadius;
    const float bias = f.fireSide == 1 ? 180.f : f.fireSide == 2 ? 90.f : f.fireSide == 3 ? -90.f : 0.f;
    const float start = 27.f + bias, sweep = 126.f;
    const float width = r <= 48.f ? 2.f : 3.f;
    const float gap = width + 4.f;
    for (int i = 0; i < 2; ++i) {
        if(i==0?!f.fireReloadEnabled:!f.fireShotEnabled)continue;
        HudLayerDrawArc(gfx, cx, cy, r - gap * i, start, sweep, width + 2.f, Gdiplus::Color(210, 5, 8, 12));
        HudLayerDrawArc(gfx, cx, cy, r - gap * i, start, sweep, width, Gdiplus::Color(200, 65, 74, 88));
    }
    if (f.fireReloading && f.fireReloadFrac > .001f)
        HudLayerDrawArc(gfx, cx, cy, r, start, sweep * f.fireReloadFrac, width,
            Gdiplus::Color(255, 212, 162, 255), Gdiplus::LineCapRound);
    if (f.fireRemainFrac > .001f)
        HudLayerDrawArc(gfx, cx, cy, r - gap, start + sweep * (1.f - f.fireRemainFrac), sweep * f.fireRemainFrac,
            width, Gdiplus::Color(255, 105, 240, 198), Gdiplus::LineCapRound);
    if (f.fireReloading && f.fireReloadFrac > .001f)
        HudLayerDrawProgressDot(gfx,cx,cy,r,start+sweep*f.fireReloadFrac,width,Gdiplus::Color(255,212,162,255));
    if (f.fireRemainFrac > .001f)
        HudLayerDrawProgressDot(gfx,cx,cy,r-gap,start+sweep*(1.f-f.fireRemainFrac),width,Gdiplus::Color(255,105,240,198));
}

bool HudLayerRenderEqual(const HudLayerSnapshot& a, const HudLayerSnapshot& b, HudLayerKind kind) {
    if (a.screenW != b.screenW || a.screenH != b.screenH) return false;
    if (kind == HudLayerKind::Ammo)
        return a.ammoOffX == b.ammoOffX && a.ammoOffY == b.ammoOffY && a.ammoRadius == b.ammoRadius
            && a.ammoThick == b.ammoThick && a.ammoA0 == b.ammoA0 && a.ammoA1 == b.ammoA1
            && a.ammoFrac == b.ammoFrac && a.ammoClip == b.ammoClip && a.ammoMaxClip == b.ammoMaxClip
            && a.ammoR == b.ammoR && a.ammoG == b.ammoG && a.ammoB == b.ammoB
            && a.cursorColor == b.cursorColor && a.ammoPreview == b.ammoPreview;
    if (kind == HudLayerKind::Reload)
        return a.reloadOffX == b.reloadOffX && a.reloadOffY == b.reloadOffY && a.reloadRadius == b.reloadRadius
            && a.reloadThick == b.reloadThick && a.reloadFrac == b.reloadFrac
            && a.reloadColor == b.reloadColor && a.reloadPreview == b.reloadPreview;
    return a.fireOffX == b.fireOffX && a.fireOffY == b.fireOffY && a.fireRadius == b.fireRadius
        && a.fireSide == b.fireSide && a.fireReloading == b.fireReloading
        && a.fireReloadEnabled==b.fireReloadEnabled && a.fireShotEnabled==b.fireShotEnabled
        && a.fireReloadFrac == b.fireReloadFrac && a.fireRemainFrac == b.fireRemainFrac;
}

bool HudLayerRender(Gdiplus::Graphics& gfx, HudLayerKind kind, const HudLayerSnapshot& frame,
	const HudLayerBounds& bounds) {
	if (gfx.GetLastStatus() != Gdiplus::Ok) return false;
	gfx.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
	gfx.SetCompositingQuality(Gdiplus::CompositingQualityDefault);
	gfx.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
	gfx.Clear(Gdiplus::Color(0, 0, 0, 0));
	if (kind == HudLayerKind::Ammo) HudLayerDrawAmmo(gfx, frame, bounds);
	else if (kind == HudLayerKind::Reload) HudLayerDrawReload(gfx, frame, bounds);
	else HudLayerDrawFireGate(gfx, frame, bounds);
	return gfx.GetLastStatus() == Gdiplus::Ok;
}
