#pragma once
#include <Windows.h>

extern bool g_optClientDspLock;
extern bool g_optClientDspOff;

void DspLockSettingsResetDefaults();
void DspLockPump();
void DspLockApplyOff(bool on);
bool DspLockShowVolume(float* out);
bool DspLockShowOff(float* out);
