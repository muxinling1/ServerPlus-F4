#pragma once
#include "hud/satellite/skeeto_instrument_layout.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"

namespace instrument {
struct Plate { const char* material; int textureHeight, usedHeight; };
inline constexpr Plate Speed{"skeeto/instruments/speed", 128, 82};
inline constexpr Plate Timer{"skeeto/instruments/round_timer", 128, 123};
inline constexpr Plate Clock{"skeeto/instruments/world_clock", 256, 182};
inline constexpr Plate Network{"skeeto/instruments/network", 512, 320};
inline constexpr Plate Memory{"skeeto/instruments/memory", 256, 194};
inline constexpr Plate Elims{"skeeto/instruments/elims", 512, 512};

// Sample fixed pixel rectangles without scaling the unrelated parts of the art.
inline bool DrawPlatePart(Plate plate, int id, int x, int y, Size s, Area dst, Area src) {
    SurfColor(255, 255, 255, 255);
    return SurfDrawTexturedUv(x + Px(s.w, dst.left), y + Px(s.h, dst.top),
        x + Px(s.w, dst.right), y + Px(s.h, dst.bottom), id,
        src.left / 512.f, float(src.top) / plate.textureHeight,
        src.right / 512.f, float(src.bottom) / plate.textureHeight);
}

inline int ResolvePlate(Plate plate, Size size, int sw, int sh) {
    if (size.w > sw || size.h > sh) return -1;
    const int id = SurfHudMat(plate.material);
    int w = 0, h = 0;
    return SurfHudMatSize(id, &w, &h) && w == 512 && h == plate.textureHeight ? id : -1;
}

inline void FillPlateArea(int x, int y, Size s, Area a, int r, int g, int b, int alpha) {
    SurfColor(r, g, b, alpha);
    SurfFill(x + Px(s.w, a.left), y + Px(s.h, a.top), x + Px(s.w, a.right), y + Px(s.h, a.bottom));
}

inline bool DrawPlate(Plate plate, bool* abs, int* ox, int* oy, int anchor,
    int sw, int sh, Size size, int* x, int* y) {
    const int id = ResolvePlate(plate, size, sw, sh);
    if (id < 0) return false;
    HudFinalizePos(abs, ox, oy, anchor, sw, sh, size.w, size.h, x, y);
    SurfColor(255, 255, 255, 255);
    return SurfDrawTexturedUv(*x, *y, *x + size.w, *y + size.h,
        id, 0.f, 0.f, 1.f, float(plate.usedHeight) / plate.textureHeight);
}

inline void DrawCenter(int x, int y, Size size, Area a, unsigned long font,
    int w, int h, COLORREF color, const wchar_t* text) {
    SurfTextAt(font, CenterX(x, size, a, w), CenterY(y, size, a, h), color, text);
}
}
