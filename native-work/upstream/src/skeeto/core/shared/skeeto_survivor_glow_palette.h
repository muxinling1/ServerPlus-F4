#pragma once
#include "hud/satellite/skeeto_hud.h"
#include "shared/skeeto_ui_text.h"
#include <Windows.h>

inline constexpr int kSurvivorGlowPreset[kTeamHudCharMax] = {
	RGB(185, 230, 255),
	RGB(180, 92, 255),
	RGB(255, 201, 40),
	RGB(36, 224, 163),
	RGB(111, 175, 69),
	RGB(240, 79, 100),
	RGB(255, 122, 34),
	RGB(57, 169, 255),
};
inline constexpr int kSurvivorGlowPalette[] = {
	RGB(255, 64, 72), RGB(255, 128, 32), RGB(255, 214, 48),
	RGB(72, 220, 112), RGB(48, 220, 220), RGB(72, 144, 255),
	RGB(176, 88, 255), RGB(255, 88, 176), RGB(245, 245, 245),
};
inline constexpr UiTextList<9> kSurvivorGlowPaletteNames = {{
	{UiId::Text_b8698a18, L"红"},
	{UiId::Text_22071f6c, L"橙"},
	{UiId::Text_9aaa1438, L"黄"},
	{UiId::Text_46c78c33, L"绿"},
	{UiId::Text_baf29bbd, L"青"},
	{UiId::Text_8f48cd1d, L"蓝"},
	{UiId::Text_63351c5b, L"紫"},
	{UiId::Text_c00a26c9, L"粉"},
	{UiId::Text_4f387c3f, L"白"},
}};
inline constexpr int kSurvivorGlowPaletteCount =
	(int)(sizeof(kSurvivorGlowPalette) / sizeof(kSurvivorGlowPalette[0]));