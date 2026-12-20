#pragma once

#include <Windows.h>

void XhairTick();
void XhairHideNow();
void XhairNotifyChanged();
void XhairShutdown();
void OverlayUiApplyHostState();
void HudLayerTick();
bool HudOverlayGetAmmoArcConfig(int* offX, int* offY, int* scalePct, int* side, bool* preview);
bool HudOverlayGetReloadRingConfig(int* offX, int* offY, int* radius, bool* preview);
bool SkeetoXhairSuppressed();
void ReachAnimRefreshSuppress();
void ReloadOverlayRefreshXhairSuppress();
void XhairResetWindowOnBoundary();
void HudOverlayFrameCommit(bool allowVisible);
void HudOverlayFireGatePaint();
bool HudOverlayFrameActive();
