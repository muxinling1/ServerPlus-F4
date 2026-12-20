#pragma once
#include <Windows.h>

struct PaintRenderProbeScope {
	bool active = false;
	bool origOpen = false;
	LARGE_INTEGER start{};
	LARGE_INTEGER origStart{};
	LONGLONG origTicks = 0;
	PaintRenderProbeScope();
	void OrigBegin();
	void OrigEnd();
	~PaintRenderProbeScope();
};

void WorldNamesStockPaintTick();
void PaintCacheLocalPawn();
void PumpGameThreadMapEnterReset();
void PumpBoundaryOverlayClear();
void ClientUxApplyMapStableCvars();
bool IdleSwapHudQuietActive();
void IdleSwapHudOnSwapEvent(const char* evName, int playerUid, int botUid);
void HudPostMissionQuietBegin(const char* why);
void HudMapEnterStableArm(const char* why);
bool IdleSwapDeferEntityHud(bool menuPreview);
