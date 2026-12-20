#pragma once

bool MemoryHudReadDc(unsigned* used, unsigned* limit);
void MemoryHudTick();
void MemoryHudCompact(wchar_t (&out)[96]);
void MemoryHudWorkerPump();
void MemoryDatacachePump();
void MemoryHudPaint();
void MemoryHudInvalidateFont();
void MemoryHudNudgeScreen(int dx, int dy);
void MemoryHudResetRuntime();
void MemoryHudClearSample();
void MemoryHudSetScanWanted(bool wanted);
void MemoryHudCmdClearDatacache(int*);
int MemoryHudBridgeState();
void MemoryHudCancelAutoClearPending();
void MemoryHudRequestManualClear();
void MemoryHudBumpSample();

int MemoryHudMenuPageCount();
bool MemoryHudMenuKey(int digit);
bool MemoryHudMenuAdjust(int dir);