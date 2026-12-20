#pragma once

#include <cstdint>
#include "settings/skeeto_scan_outline_settings.h"
#include "settings/skeeto_scan_outline_settings.h"

struct ClientClass;
struct CampaignOutlineSlot {
	int handle = 0;
	int kind = 0;
	int before[4]{};
	int written[4]{};
};

void CampaignOutlinePump();
void InteractScanPump();
void SupplyScanPump();

extern bool g_campaignOutlineRejected;

extern bool g_interactScanArm;
extern bool g_interactScanRelease;
extern bool g_supplyScanArm;
extern bool g_supplyScanRelease;

extern bool g_supplyScanHudLive;
extern int g_supplyScanHudKinds;
extern uint16_t g_supplyScanHudCount[kSupplyScanKindCount];
extern uint8_t g_supplyScanHudSeen[256];

bool CampaignOutlineResolve();
bool CampaignOutlineAcquire(CampaignOutlineSlot& slot, void* entity, int handle, int kind, int color, int range);
void CampaignOutlineRestore(CampaignOutlineSlot& slot);
int CampaignOutlineHandle(void* entity);
void CampaignOutlineWriteColor(void* entity, int color);
void CampaignOutlineInvokeSetGlowType(void* glowEntity, int type);
int CampaignOutlineGlowOffset();
int CampaignOutlineGlowTypeOffset();
ClientClass* CampaignOutlineCarClass();

#include "clientux/scan/skeeto_alarm_car_glow.h"
void CampaignOutlineForgetSlot(CampaignOutlineSlot& slot);