#pragma once

constexpr int kSupplyScanSlotMin = 32;
constexpr int kSupplyScanSlotMax = 512;
constexpr int kSupplyScanKindCount = 46;

extern bool g_optCampaignTankPropOutline;
extern bool g_optCampaignWitchOutline;
extern bool g_optCampaignTankBodyOutline;
extern bool g_optLaserSightOutline;
extern bool g_optInteractScan;
extern int g_interactScanRadius;
extern int g_interactScanHoldSec;
extern int g_interactScanColor;
extern int g_interactScanSel;
extern int g_campaignTankBodyColor;
extern int g_campaignTankPropColor;
extern int g_campaignWitchColor;
extern int g_campaignOutlineRange;
extern bool g_optAlarmCarGlow;
extern int g_optAlarmCarGlowRange;
extern int g_optAlarmCarGlowColor;

extern bool g_optSupplyScan;
extern bool g_optSupplyScanSound;
extern bool g_optSupplyScanFx;
extern bool g_optSupplyScanHud;
extern bool g_supplyScanHudAbs;
extern int g_supplyScanHudAlign;
extern int g_supplyScanHudOffX;
extern int g_supplyScanHudOffY;
extern int g_supplyScanHudFont;
extern int g_supplyScanHudScale;
extern int g_supplyScanRadius;
extern int g_supplyScanHoldSec;
extern int g_supplyScanSlotLimit;
extern unsigned long long g_supplyScanFilter;
extern unsigned g_supplyScanCatGate;
extern int g_supplyScanColor[4];

void ScanOutlineSettingsResetDefaults();