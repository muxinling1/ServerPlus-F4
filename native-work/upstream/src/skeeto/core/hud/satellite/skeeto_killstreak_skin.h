#pragma once
#include "bus/helpers/skeeto_surf_helpers.h"

namespace killstreak_hud {
inline constexpr int kDefaultStyle = 1;
constexpr int NormalizeStyle(int style) { return style >= 0 && style <= 2 ? style : kDefaultStyle; }
constexpr int NextStyle(int style) { return (NormalizeStyle(style) + 1) % 3; }

struct Area { int left, top, right, bottom; }; // Percent of the visible plate.
struct Plate {
    const char* material;
    int textureHeight, usedRows;
    Area title, subtitle, count;
};
inline constexpr Plate kPlates[] = {
    {"skeeto/killstreak/style_1", 256, 212, {25, 20, 66, 45}, {25, 51, 66, 78}, {69, 15, 94, 79}},
    {"skeeto/killstreak/style_2", 512, 321, {65, 60, 88, 72}, {}, {32, 32, 61, 60}},
};
struct Skin {
    const Plate* plate = nullptr;
    int id = -1;
    explicit operator bool() const { return plate != nullptr; }
};

inline Skin Resolve(int style) {
    if (style == 0) return {};
    const auto& plate = kPlates[NormalizeStyle(style) - 1];
    const int id = SurfHudMat(plate.material);
    int w = 0, h = 0;
    if (!SurfHudMatSize(id, &w, &h) || w != 1024 || h != plate.textureHeight) return {};
    return {&plate, id};
}

inline int Height(Skin skin, int width) {
    return (width * skin.plate->usedRows + 512) / 1024;
}

inline bool Draw(Skin skin, int x, int y, int w, int h, int alpha) {
    SurfColor(255, 255, 255, alpha);
    return SurfDrawTexturedUv(x, y, x + w, y + h, skin.id,
        0.f, 0.f, 1.f, float(skin.plate->usedRows) / skin.plate->textureHeight);
}
}
