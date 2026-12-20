#pragma once
#include "bus/helpers/skeeto_surf_helpers.h"

extern int g_worldInteractionStyle;
extern int g_selfInteractionStyle;

namespace interaction_hud {
inline constexpr int kDefaultStyle = 2;
inline constexpr int kPrintStyle = 3;
constexpr int NormalizeStyle(int style) { return style >= 0 && style <= kPrintStyle ? style : kDefaultStyle; }
constexpr int NextStyle(int style) { return (NormalizeStyle(style) + 1) % (kPrintStyle + 1); }

inline void DrawPrint(int x, int y, int w, int h, float frac) {
    SurfColor(16,15,12,108);
    SurfFill(x-2,y-2,x+w+2,y+h+2);
    SurfColor(255,239,208,62);
    SurfFill(x,y,x+w,y+h);
    const int fill = int(frac*w+.5f);
    if (fill > 0) {
        SurfColor(255,239,208,255);
        SurfFill(x,y,x+fill,y+h);
        SurfColor(255,80,57,255);
        SurfFill(x+fill-1,y-2,x+fill+1,y+h+2);
    }
    SurfColor(16,15,12,148);
    for (int i=1;i<4;++i) SurfFill(x+w*i/4,y,x+w*i/4+1,y+h);
}

struct Plate {
    const char* material;
    int baseRows;
    int left, right, top, bottom; // Fill slot in hundredths of the visible base.
};
inline constexpr Plate kPlates[] = {
    {"skeeto/interaction/style_1", 131, 15, 91, 34, 69},
    {"skeeto/interaction/style_2", 178, 11, 88, 66, 88},
};
struct Skin {
    const Plate* plate = nullptr;
    int id = -1;
    explicit operator bool() const { return plate != nullptr; }
};

inline Skin Resolve(int style) {
    if (style == 0 || style == kPrintStyle) return {};
    const auto& plate = kPlates[NormalizeStyle(style) - 1];
    const int id = SurfHudMat(plate.material);
    int w = 0, h = 0;
    if (!SurfHudMatSize(id, &w, &h) || w != 1024 || h != 256) return {};
    return {&plate, id};
}

inline int Height(Skin skin, int width) {
    return (width * skin.plate->baseRows + 512) / 1024;
}

// One atlas: the trimmed base at the top and a full-width fill in rows 224–247.
inline bool Draw(Skin skin, int x, int y, int w, int h, float frac) {
    const auto& p = *skin.plate;
    SurfColor(255, 255, 255, 255);
    if (!SurfDrawTexturedUv(x, y, x + w, y + h, skin.id,
        0.f, 0.f, 1.f, p.baseRows / 256.f)) return false;
    const int left = w * p.left / 100;
    const int track = w * p.right / 100 - left;
    const int filled = static_cast<int>(track * frac + 0.5f);
    if (filled > 0)
        SurfDrawTexturedUv(x + left, y + h * p.top / 100, x + left + filled,
            y + h * p.bottom / 100, skin.id, 0.f, 224.f / 256, frac, 248.f / 256);
    return true;
}
}
