#pragma once
#include "bus/helpers/skeeto_surf_helpers.h"

namespace shove_hud {
inline constexpr bool kDefaultTexture = true;

inline int Resolve(bool textured) {
    if (!textured) return 0;
    const int id = SurfHudMat("skeeto/shove/fatigue");
    int w = 0, h = 0;
    return SurfHudMatSize(id, &w, &h) && w == 512 && h == 256 ? id : 0;
}

inline bool Blit(int id, int x, int y, int w, int h, int bx, int by, int bw, int bh, float part = 1.f) {
    // Inset by half a texel: never sample the transparent separator between atlas tiles.
    return SurfDrawTexturedUv(x, y, x + w, y + h, id,
        (bx + .5f) / 512.f, (by + .5f) / 256.f,
        (bx + .5f + (bw - 1) * part) / 512.f, (by + bh - .5f) / 256.f);
}

inline bool Draw(int id, int x, int y, int w, int h, int capWidth,
    int rowX, int rowY, int slot, int gap, int maxPenalty, int penalty, float cooldown) {
    const int cap = capWidth * 2 < w ? capWidth : (w - 1) / 2;
    if (id <= 0 || cap <= 0 || h <= 0 || slot <= 0 || maxPenalty <= 0) return false;
    SurfColor(255, 255, 255, 255);
    if (!Blit(id, x, y, cap, h, 4, 4, 88, 112)) return false;
    Blit(id, x + cap, y, w - 2 * cap, h, 92, 4, 208, 112);
    Blit(id, x + w - cap, y, cap, h, 300, 4, 88, 112);

    const int filledGlyph = penalty >= maxPenalty ? 164 : 84;
    for (int i = 0; i < maxPenalty; ++i)
        Blit(id, rowX + i * (slot + gap), rowY, slot, slot, i < penalty ? filledGlyph : 4, 128, 72, 72);

    const int trackX = rowX;
    const int trackW = maxPenalty * (slot + gap) - gap;
    const int trackY = rowY + slot + 3;
    const int trackH = slot >= 12 ? slot / 2 : 6;
    Blit(id, trackX, trackY, trackW, trackH, 4, 208, 384, 20);
    const float fraction = cooldown > 1.f ? 1.f : cooldown;
    const int fillW = static_cast<int>((trackW - 2) * fraction + .5f);
    if (fraction > 0.f && fillW > 0)
        Blit(id, trackX + 1, trackY + 1, fillW, trackH - 2, 4, 236, 384, 12, fraction);
    return true;
}
}
