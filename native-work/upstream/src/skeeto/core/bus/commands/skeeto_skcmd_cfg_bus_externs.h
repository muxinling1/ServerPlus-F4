#pragma once
#include <Windows.h>
#include <cstdint>

int CmdArgC(const int* cmd);
const char* CmdArg(const int* cmd, int i);
void ConEcho(const char* s);
void SaveSettings();

extern bool g_optCfgOverride;
extern bool g_optCfgOverrideRestore;
extern char g_cfgOverridePreset[64];
extern int g_cfgOvPresetCount;
extern int g_cfgOvPresetIdx;
extern bool g_cfgOvNeedScan;
constexpr int kCfgOvMaxPresets = 16;
constexpr int kCfgOvIdMax = 48;
extern char g_cfgOvPresets[kCfgOvMaxPresets][kCfgOvIdMax];
extern int g_cfgOvTouchedCount;

void CfgOvMenuScanPresets();
bool CfgOvMenuLoadCurrent();
void CfgOvMenuApply(bool chapterEdge);
bool CfgOvMenuCycle(int delta, bool applyNow);
void CfgOvMenuRestoreTouched();
bool CfgOvMenuSetById(const char* id, bool applyNow);
