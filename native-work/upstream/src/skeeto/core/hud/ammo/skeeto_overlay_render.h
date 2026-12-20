#pragma once

#include "hud/ammo/skeeto_overlay_frame.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace Gdiplus { class Graphics; }

enum class HudLayerKind { Ammo, Reload, FireGate };
struct HudLayerBounds { int left, top, width, height, centerX, centerY; };

COLORREF OverlayHudColor(int index);
bool HudLayerCalcBounds(const HudLayerSnapshot& frame, HudLayerKind kind, HudLayerBounds* out);
bool HudLayerRenderEqual(const HudLayerSnapshot& a, const HudLayerSnapshot& b, HudLayerKind kind);
bool HudLayerRender(Gdiplus::Graphics& gfx, HudLayerKind kind, const HudLayerSnapshot& frame,
	const HudLayerBounds& bounds);

// Release on the owning UI thread before ending its GDI+ session.
void HudLayerReleaseFont();
