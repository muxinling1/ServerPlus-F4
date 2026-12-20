#pragma once
#include <Windows.h>
#include <cstdint>

int CmdArgC(const int* cmd);
const char* CmdArg(const int* cmd, int i);
void ConEcho(const char* s);
void MenuMarkDirty();
bool ListenDetectHost();
bool EngInGame();

extern bool g_optHideAllCustomHud;
extern bool g_optPauseSampling;
extern bool g_optLocalBug;
extern bool g_optClientAcidOutline;
extern bool g_optCampaignTankPropOutline;
extern bool g_optCampaignTankBodyOutline;
extern bool g_optCampaignWitchOutline;
extern bool g_optLaserSightOutline;
extern bool g_optInteractScan;
extern bool g_optHideAllWorldHud;
extern bool g_interactScanArm;
extern bool g_optLocalCharChange;

void ClientUxAcidOutlineClear();
struct XhairSettings { bool hideAll; };
extern XhairSettings g_xhairSettings;
void XhairNotifyChanged();
void XhairTick();
void ClientUxAcidOutlineClear();
void LocalPlaySetCharChangeEnabled(bool on, const char* reason);
int LocalPlayCharacterFromToken(const char* token);
void LocalPlayQueueCharacter(int character);
