#pragma once

#include <cstdio>

namespace Gdiplus { class Graphics; }

constexpr int kXhairStyleCount = 20;
constexpr int kXhairTpStyleCount = 4;

struct XhairTune { int color, size, length, gap, thick, dot, outline, alpha; };
struct XhairTpTune { int length, gap, thick, dot; };

struct XhairSettings {
	bool enabled = false;
	bool ringEnabled = false;
	bool hideAll = false;
	bool hideOnReach = false;
	bool thirdPersonEnabled = false;
	int ringColor = 1;
	int ringMode = 2;
	int ringAlpha = 70;
	bool textureEnabled = false;
	bool textureFullscreen = false;
	int textureSize = 80;
	char textureMaterial[80]{};
	int style = 1;
	int thirdPersonStyle = 0;
	int thirdPersonColor = 2;
	int thirdPersonSize = 100;
};
extern XhairSettings g_xhairSettings;
extern bool g_optGunDebugSpread;

struct XhairLoadContext {
	XhairLoadContext();
	XhairTune xhairOldShare;
	bool hadXhairPer = false;
	bool hadXhairOldShare = false;
};

void XhairResetSettingsDefaults();
void XhairSettingsLoadBegin();
void XhairSettingsLoadEnd();
bool XhairLoadSetting(const char* line, XhairLoadContext& ctx);
void XhairFinishLoading(const XhairLoadContext& ctx);
void ClampXhair();
void XhairSavePrimarySettings(FILE* f);
void XhairSaveDebugSpreadSetting(FILE* f);
void XhairSaveVisibilitySettings(FILE* f);
void XhairSaveStyleSettings(FILE* f);

XhairTune& XhairT();
const wchar_t* XhairStyleName();
void XhairResetCurrentStyle();
const XhairTpTune& XhairTpT();
const wchar_t* XhairTpStyleName();
const wchar_t* XhairRingModeName();
int XhairRingAlphaEngine();
bool TexXhairIsVanillaTest(const char* mat);
void TexXhairRememberCurrent();
void TexXhairApplyCurrent();
void TexXhairApplyCurrentOrDefault();

void XhairSetDrawHeight(int height);
int XhairDrawHeight();
float XhairScaleF(int logical, float minv);
int XhairWantWin();
int XhairStyleSig();
void XhairDrawAll(Gdiplus::Graphics& graphics, float cx, float cy);
