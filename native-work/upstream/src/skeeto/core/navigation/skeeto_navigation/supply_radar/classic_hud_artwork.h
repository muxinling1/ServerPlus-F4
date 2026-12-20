#pragma once
// Classic HUD artwork — data lives in classic_hud_artwork.cpp.
namespace classic_hud_artwork {
constexpr unsigned Width = 256, Height = 64, Count = 35, Stride = Width * Height * 4;
constexpr unsigned PackedSize = 431436;
struct Meta { unsigned short sourceWidth, sourceHeight; unsigned char red, green, blue; };
extern const Meta meta[];
extern const unsigned char packed[PackedSize];
}
