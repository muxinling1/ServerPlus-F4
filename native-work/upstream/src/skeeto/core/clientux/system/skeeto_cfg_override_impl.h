#pragma once

enum CfgOvLimits {
	kCfgOvMaxPresets = 16,
	kCfgOvMaxLines = 64,
	kCfgOvLineMax = 240,
	kCfgOvIdMax = 48,
	kCfgOvMaxFileBytes = 64u * 1024u,
	kCfgOvMaxTracked = 96
};

extern char g_cfgOvPresets[CfgOvLimits::kCfgOvMaxPresets][CfgOvLimits::kCfgOvIdMax];
extern int g_cfgOvPresetCount;
extern int g_cfgOvPresetIdx;
extern int g_cfgOvTouchedCount;

void CfgOvScanPresets();
bool CfgOvLoadCurrent();
void CfgOvApply(bool chapterEdge);
bool CfgOvCycle(int delta, bool applyNow);
bool CfgOvSetById(const char* id, bool applyNow);
void CfgOvRestoreTouched();
