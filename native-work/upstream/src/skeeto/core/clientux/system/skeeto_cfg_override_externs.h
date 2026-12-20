#pragma once

constexpr int kCfgOverridePresetMax = 48;

extern bool g_optCfgOverride;
extern bool g_optCfgOverrideRestore;
extern char g_cfgOverridePreset[kCfgOverridePresetMax];
extern bool g_cfgOvNeedScan;
extern bool g_cfgOvLoaded;

extern char g_cfgOvLines[64][240];
extern int g_cfgOvLineCount;
extern int g_cfgOvPresetCount;
extern int g_cfgOvPresetIdx;
extern int g_cfgOvTouchedCount;

void CfgOvMenuScanPresets();
bool CfgOvMenuLoadCurrent();
void CfgOvMenuApply(bool chapterEdge);
bool CfgOvMenuCycle(int delta, bool applyNow);
void CfgOvMenuRestoreTouched();
bool CfgOvMenuSetById(const char* id, bool applyNow);
