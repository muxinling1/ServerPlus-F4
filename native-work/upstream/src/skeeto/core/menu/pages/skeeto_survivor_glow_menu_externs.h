#pragma once

extern int g_survivorGlowSel;
extern int g_glowStateSel;
extern int g_survivorGlowRenderSel;

void SurvivorGlowConfigChanged();
void SurvivorGlowDescribeW(int character, wchar_t* out, size_t cap);
void GlowStateDescribeW(int kind, wchar_t* out, size_t cap);