#include "menu/pages/skeeto_survivor_glow_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "clientux/system/skeeto_no_corpse.h"
#include "shared/skeeto_survivor_glow_palette.h"

static int GlowStateMenuIndex(int kind) {
	if (kind < 0 || kind >= kGlowStateCvarCount) return 0;
	const int color = g_glowStateColor[kind];
	if (color < 0) return 0;
	for (int i = 0; i < kSurvivorGlowPaletteCount; ++i)
		if (color == kSurvivorGlowPalette[i]) return i + 1;
	return -1;
}

void GlowStateDescribeW(int kind, wchar_t* out, size_t cap) {
	if (!out || cap == 0) return;
	out[0] = 0;
	if (kind < 0 || kind >= kGlowStateCvarCount) return;
	const int color = g_glowStateColor[kind];
	const int idx = GlowStateMenuIndex(kind);
	if (idx == 0) {
		wcsncpy(out, UiText(UiId::Text_a90d2811, L"启用前原值"), cap - 1);
		out[cap - 1] = 0;
		return;
	}
	const int r = color & 0xFF, g = (color >> 8) & 0xFF, b = (color >> 16) & 0xFF;
	if (idx > 0)
		swprintf_s(out, cap, L"%s #%02X%02X%02X", kSurvivorGlowPaletteNames[idx - 1], r, g, b);
	else
		swprintf_s(out, cap, UiText(UiId::Text_8d6db2d8, L"自定义 #%02X%02X%02X"), r, g, b);
}

static void GlowStateCycleSelected(int delta) {
	if (g_glowStateSel < 0 || g_glowStateSel >= kGlowStateCvarCount) g_glowStateSel = 0;
	const int count = kSurvivorGlowPaletteCount + 1;
	int idx = GlowStateMenuIndex(g_glowStateSel);
	if (idx < 0) idx = 1;
	idx = (idx + (delta < 0 ? -1 : 1) + count) % count;
	g_glowStateColor[g_glowStateSel] = idx == 0 ? -1 : kSurvivorGlowPalette[idx - 1];
	ClientUxApplyForceCvars(true);
	SaveSettings();
	EngClientCmd("play buttons/button14");
}

static int SurvivorGlowMenuIndex(int character) {
	if (character < 0 || character >= kTeamHudCharMax) return 0;
	const int color = g_survivorGlowColor[character];
	if (color < 0) return 0;
	if (color == kSurvivorGlowPreset[character]) return 1;
	for (int i = 0; i < kSurvivorGlowPaletteCount; ++i)
		if (color == kSurvivorGlowPalette[i]) return i + 2;
	return -1;
}

void SurvivorGlowDescribeW(int character, wchar_t* out, size_t cap) {
	if (!out || cap == 0) return;
	out[0] = 0;
	if (character < 0 || character >= kTeamHudCharMax) return;
	const int color = g_survivorGlowColor[character];
	const int idx = SurvivorGlowMenuIndex(character);
	if (idx == 0) {
		wcsncpy(out, UiText(UiId::Text_69c11909, L"服务器默认"), cap - 1);
		out[cap - 1] = 0;
		return;
	}
	const int r = color & 0xFF, g = (color >> 8) & 0xFF, b = (color >> 16) & 0xFF;
	if (idx == 1)
		swprintf_s(out, cap, UiText(UiId::Text_ee61609c, L"SKT预设 #%02X%02X%02X"), r, g, b);
	else if (idx >= 2)
		swprintf_s(out, cap, L"%s #%02X%02X%02X", kSurvivorGlowPaletteNames[idx - 2], r, g, b);
	else
		swprintf_s(out, cap, UiText(UiId::Text_8d6db2d8, L"自定义 #%02X%02X%02X"), r, g, b);
}

static void SurvivorGlowCycleSelected(int delta) {
	if (g_survivorGlowSel < 0 || g_survivorGlowSel >= kTeamHudCharMax) g_survivorGlowSel = 0;
	const int count = kSurvivorGlowPaletteCount + 2;
	int idx = SurvivorGlowMenuIndex(g_survivorGlowSel);
	if (idx < 0) idx = 1;
	idx = (idx + (delta < 0 ? -1 : 1) + count) % count;
	if (idx == 0) g_survivorGlowColor[g_survivorGlowSel] = -1;
	else if (idx == 1) g_survivorGlowColor[g_survivorGlowSel] = kSurvivorGlowPreset[g_survivorGlowSel];
	else g_survivorGlowColor[g_survivorGlowSel] = kSurvivorGlowPalette[idx - 2];
	SurvivorGlowConfigChanged();
	SaveSettings();
}

static void SurvivorGlowAdjustRender(int delta) {
	int* value = g_survivorGlowRenderSel == 1
		? &g_survivorGlowBlurPct : &g_survivorGlowBrightnessPct;
	*value = ClampAdd(*value, delta < 0 ? -10 : 10, 50, 200);
	ClientUxApplyForceCvars(true);
	SaveSettings();
	Log("survivor glow render: brightness=%d blur=%d selected=%d",
		g_survivorGlowBrightnessPct, g_survivorGlowBlurPct, g_survivorGlowRenderSel);
	EngClientCmd("play buttons/button14");
}

bool SurvivorGlowMenuKey(int digit) {
	if (g_menuPage != kMenuPageSurvivorGlow) return false;
	if (digit == 0) {
		g_menuPage = 9;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const SurvivorGlowMenuItem* item = SurvivorGlowMenuItemAt(g_menuSub, digit);
	if (!item) return true;
	switch (item->action) {
	case SurvivorGlowMenuAction::SelectSurvivor:
		g_survivorGlowSel = item->valueIndex;
		EngClientCmd("play buttons/button14");
		break;
	case SurvivorGlowMenuAction::ToggleAlways:
		g_optSurvivorGlowAlways = !g_optSurvivorGlowAlways;
		SurvivorGlowConfigChanged();
		SaveSettings();
		EngClientCmd("play buttons/button14");
		break;
	case SurvivorGlowMenuAction::SelectBrightness:
	case SurvivorGlowMenuAction::SelectBlur:
		g_survivorGlowRenderSel = item->valueIndex;
		EngClientCmd("play buttons/button14");
		break;
	case SurvivorGlowMenuAction::ResetRenderValues:
		g_survivorGlowBrightnessPct = 100;
		g_survivorGlowBlurPct = 100;
		ClientUxApplyForceCvars(true);
		SaveSettings();
		EngClientCmd("play buttons/button14");
		break;
	case SurvivorGlowMenuAction::SelectStateColor:
		g_glowStateSel = item->valueIndex;
		g_survivorGlowRenderSel = item->valueIndex + 2;
		EngClientCmd("play buttons/button14");
		break;
	case SurvivorGlowMenuAction::ResetStateColors:
		for (int i = 0; i < kGlowStateCvarCount; ++i) g_glowStateColor[i] = -1;
		ClientUxApplyForceCvars(true);
		SaveSettings();
		EngClientCmd("play buttons/button14");
		break;
	default:
		return true;
	}
	return true;
}

bool SurvivorGlowMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageSurvivorGlow) return false;
	if (SurvivorGlowMenuCharacterPage(g_menuSub)) SurvivorGlowCycleSelected(dir);
	else if (g_survivorGlowRenderSel <= 1) SurvivorGlowAdjustRender(dir);
	else GlowStateCycleSelected(dir);
	return true;
}