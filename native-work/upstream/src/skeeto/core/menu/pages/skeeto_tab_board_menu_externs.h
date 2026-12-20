#pragma once
#include <Windows.h>

extern int g_tbCmdDone;
extern DWORD g_tbCmdDoneUntil;

const wchar_t* PanelStyleBgName(int i);
const wchar_t* PanelStyleAccentName(int i);
const wchar_t* PanelStyleTextName(int i);
const wchar_t* PanelStyleBorderName(int i);

void MenuBumpHudScaleBridge(int* scale, int delta);
int CycleStepBridge(int v, int lo, int hi, int step);
bool PanelStyleMenuDigitBridge(struct PanelStyle* st, const struct PanelStyle& def, int digit);