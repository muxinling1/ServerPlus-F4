#pragma once

#include "bus/skeeto_host.h"
#include "clientux/system/skeeto_spotlight.h"

#include <cstdio>

struct BotNameDef {
	const char* setting;
	const wchar_t* role;
	const char* localizeToken;
};

extern const BotNameDef kBotNameDefs[kBotNameCount];

extern bool g_optClientInfectedHp;
extern bool g_optClientInfectedHpCompact;

extern bool g_optClientDmgNum;
extern int g_optClientDmgNumSize;
enum class DmgNumMotion { Scatter, Rise, Drift, Still, Count };
extern DmgNumMotion g_dmgNumMotion;
extern int g_optClientDmgCritThresh;
extern int g_optClientDmgCritThresh2;

extern bool g_optClientDirectorHud;
extern bool g_optClientForceFog;
extern bool g_optClientForceFarZ;
extern bool g_optClientForceMeleeSwing;
extern bool g_optClientForceFlashlight;
extern bool g_optClientDisableWeather;
extern bool g_optClientFullbright;
struct SceneViewSettings {
	bool steady = false;
};
extern SceneViewSettings g_sceneView;
extern bool g_optClientNoGroundCorpses;
extern bool g_optClientNoModelDecals;
extern bool g_optClientDisableColorCorrection;
extern bool g_optClientDisableColorCorrectionEntities;
extern bool g_optClientDisableFirstPersonTracers;

constexpr int kDmgNumSizeN = 6;
extern const int kDmgNumSizeVals[kDmgNumSizeN];
constexpr int kDmgCritThreshN = 6;
constexpr int kDmgCritThresh2N = 7;

int ClientDmgNumFontPx();
int ClientDmgNumCritFontPx();
int ClientDmgCritThreshValue();
int ClientDmgCritThresh2Value();
void ClientVisualSettingsClampDmgCrit();
int ClientDmgCritTier(int damage);
bool ClientDmgNumCycleSize(int dir);
void ClientDmgNumOnSizeChanged();

extern char g_clientBotNamesUtf8[kBotNameCount][96];

void ClientVisualSettingsResetDefaults();
void ClientVisualSettingsLoadBegin();
void BotNameLoadUtf8Value(int role, const char* value);
void BotNameToUtf8(int role, char* out, int outN);