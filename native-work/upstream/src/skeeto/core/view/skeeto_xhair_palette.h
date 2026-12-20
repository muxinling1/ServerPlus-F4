#pragma once

#include "shared/skeeto_ui_text.h"
#include <Windows.h>

inline constexpr int kXhairColorCount = 10;
inline constexpr UiTextList<kXhairColorCount> kXhairColorNames = {{
	{UiId::ColorWhite, L"白"}, {UiId::ColorGreen, L"绿"}, {UiId::ColorCyan, L"青"},
	{UiId::ColorRed, L"红"}, {UiId::ColorYellow, L"黄"}, {UiId::ColorOrange, L"橙"},
	{UiId::ColorPink, L"粉"}, {UiId::ColorBlue, L"蓝"}, {UiId::ColorLime, L"黄绿"},
	{UiId::ColorMint, L"水绿"}
}};
inline constexpr COLORREF kXhairColorRgb[kXhairColorCount] = {
	RGB(255, 255, 255), RGB(0, 255, 0), RGB(0, 255, 255), RGB(255, 40, 40), RGB(255, 220, 0),
	RGB(255, 140, 0), RGB(255, 80, 180), RGB(80, 140, 255), RGB(180, 255, 0), RGB(0, 200, 120)
};
