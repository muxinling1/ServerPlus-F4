#pragma once
#include <cwchar>

// The VTF stores 512 x 144 of artwork in a 512 x 256 canvas. The
// caps are baked into the art; only the clear center is stretched.
namespace mate_card {
constexpr int TextureWidth = 512, TextureHeight = 256, ArtHeight = 144;
constexpr int LeftPixels = 156, RightPixels = 56;
struct Layout { int left, right, width, textWidth; };

constexpr Layout Measure(int height, int text, int pad, int available) {
    const int left = (height * LeftPixels + ArtHeight / 2) / ArtHeight;
    const int right = (height * RightPixels + ArtHeight / 2) / ArtHeight;
    const int fixed = left + right + 2 * pad;
    if (available < fixed + pad) return {};
    const int wanted = fixed + (text > pad ? text : pad);
    const int width = wanted < available ? wanted : available;
    return { left, right, width, width - fixed };
}

template<class Width>
void FitText(wchar_t* text, int limit, Width measure) {
    if (measure(text) <= limit) return;
    for (int n = static_cast<int>(std::wcslen(text)) - 1; n >= 0; --n) {
        if (n > 0 && text[n - 1] >= 0xD800 && text[n - 1] <= 0xDBFF) --n;
        text[n] = L'\u2026';
        text[n + 1] = 0;
        if (measure(text) <= limit) return;
    }
    text[0] = 0;
}
}
