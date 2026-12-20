#include "settings/skeeto_scan_outline_settings.h"

#include "clientux/scan/skeeto_acid_outline.h"
#include "clientux/scan/skeeto_alarm_car_glow.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

bool g_optCampaignTankPropOutline = false;
bool g_optCampaignWitchOutline = false;
bool g_optCampaignTankBodyOutline = false;
bool g_optLaserSightOutline = false;
bool g_optInteractScan = false;
int g_interactScanRadius = 2000;
int g_interactScanHoldSec = 6;
int g_interactScanColor = 3;
int g_campaignTankBodyColor = 5;
int g_campaignTankPropColor = 4;
int g_campaignWitchColor = 7;
int g_campaignOutlineRange = 1500;
bool g_optAlarmCarGlow = false;
int g_optAlarmCarGlowRange = 2000;
int g_optAlarmCarGlowColor = 4;

bool g_optSupplyScan = false;
bool g_optSupplyScanSound = true;
bool g_optSupplyScanFx = true;
bool g_optSupplyScanHud = true;
bool g_supplyScanHudAbs = false;
int g_supplyScanHudAlign = 1;
int g_supplyScanHudOffX = 28;
int g_supplyScanHudOffY = 88;
int g_supplyScanHudFont = 16;
int g_supplyScanHudScale = 100;
int g_supplyScanRadius = 1600;
int g_supplyScanHoldSec = 5;
int g_supplyScanSlotLimit = 192;
unsigned long long g_supplyScanFilter = (1ull << kSupplyScanKindCount) - 1ull;
unsigned g_supplyScanCatGate = 0x1Fu;
int g_supplyScanColor[4] = { 0, 2, 3, 4 };

static void ScanOutlineSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "campaign_tank_prop_outline=%d\n", g_optCampaignTankPropOutline ? 1 : 0);
	fprintf(f, "campaign_witch_outline=%d\n", g_optCampaignWitchOutline ? 1 : 0);
	fprintf(f, "campaign_tank_body_outline=%d\n", g_optCampaignTankBodyOutline ? 1 : 0);
	fprintf(f, "campaign_tank_body_outline_color=%d\n", g_campaignTankBodyColor);
	fprintf(f, "campaign_tank_prop_outline_color=%d\n", g_campaignTankPropColor);
	fprintf(f, "campaign_witch_outline_color=%d\n", g_campaignWitchColor);
	fprintf(f, "campaign_outline_range=%d\n", g_campaignOutlineRange);
	fprintf(f, "laser_sight_outline=%d\n", g_optLaserSightOutline ? 1 : 0);
	fprintf(f, "interact_scan=%d\n", g_optInteractScan ? 1 : 0);
	fprintf(f, "interact_scan_radius=%d\n", g_interactScanRadius);
	fprintf(f, "interact_scan_hold=%d\n", g_interactScanHoldSec);
	fprintf(f, "interact_scan_color=%d\n", g_interactScanColor);
	fprintf(f, "client_alarm_car_glow=%d\n", g_optAlarmCarGlow ? 1 : 0);
	fprintf(f, "client_alarm_car_glow_range=%d\n", g_optAlarmCarGlowRange);
	fprintf(f, "client_alarm_car_glow_color=%d\n", g_optAlarmCarGlowColor);
	fprintf(f, "supply_scan=%d\nsupply_scan_sound=%d\nsupply_scan_fx=%d\nsupply_scan_radius=%d\nsupply_scan_seconds=%d\nsupply_scan_limit=%d\n",
		g_optSupplyScan ? 1 : 0, g_optSupplyScanSound ? 1 : 0, g_optSupplyScanFx ? 1 : 0,
		g_supplyScanRadius, g_supplyScanHoldSec, g_supplyScanSlotLimit);
	fprintf(f, "supply_scan_kinds=%llx\nsupply_scan_cat=%u\n", g_supplyScanFilter, g_supplyScanCatGate & 0x1Fu);
	fprintf(f, "supply_scan_hud=%d\nsupply_scan_hud_abs=%d\nsupply_scan_hud_align=%d\nsupply_scan_hud_offset_x=%d\nsupply_scan_hud_offset_y=%d\nsupply_scan_hud_font=%d\nsupply_scan_hud_scale=%d\n",
		g_optSupplyScanHud ? 1 : 0, g_supplyScanHudAbs ? 1 : 0, g_supplyScanHudAlign,
		g_supplyScanHudOffX, g_supplyScanHudOffY, g_supplyScanHudFont, g_supplyScanHudScale);
	fprintf(f, "supply_scan_color=%d,%d,%d,%d\n",
		g_supplyScanColor[0], g_supplyScanColor[1], g_supplyScanColor[2], g_supplyScanColor[3]);
}

static void ScanOutlineSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "campaign_tank_prop_outline") && sscanf(value, "%d", &v) == 1)
		g_optCampaignTankPropOutline = v != 0;
	else if (!_stricmp(key, "campaign_tank_body_outline") && sscanf(value, "%d", &v) == 1)
		g_optCampaignTankBodyOutline = v != 0;
	else if (!_stricmp(key, "campaign_tank_body_outline_color") && sscanf(value, "%d", &v) == 1)
		g_campaignTankBodyColor = AcidOutlineNormColor(v);
	else if (!_stricmp(key, "campaign_witch_outline") && sscanf(value, "%d", &v) == 1)
		g_optCampaignWitchOutline = v != 0;
	else if (!_stricmp(key, "campaign_tank_prop_outline_color") && sscanf(value, "%d", &v) == 1)
		g_campaignTankPropColor = AcidOutlineNormColor(v);
	else if (!_stricmp(key, "campaign_witch_outline_color") && sscanf(value, "%d", &v) == 1)
		g_campaignWitchColor = AcidOutlineNormColor(v);
	else if (!_stricmp(key, "campaign_outline_range") && sscanf(value, "%d", &v) == 1)
		g_campaignOutlineRange = v == 600 || v == 1000 || v == 2000 ? v : 1500;
	else if (!_stricmp(key, "laser_sight_outline") && sscanf(value, "%d", &v) == 1)
		g_optLaserSightOutline = v != 0;
	else if (!_stricmp(key, "interact_scan") && sscanf(value, "%d", &v) == 1)
		g_optInteractScan = v != 0;
	else if (!_stricmp(key, "interact_scan_radius") && sscanf(value, "%d", &v) == 1)
		g_interactScanRadius = v < 400 ? 400 : v > 3200 ? 3200 : v;
	else if (!_stricmp(key, "interact_scan_hold") && sscanf(value, "%d", &v) == 1)
		g_interactScanHoldSec = v < 1 ? 1 : v > 15 ? 15 : v;
	else if (!_stricmp(key, "interact_scan_color") && sscanf(value, "%d", &v) == 1)
		g_interactScanColor = AcidOutlineNormColor(v);
	else if (!_stricmp(key, "client_alarm_car_glow") && sscanf(value, "%d", &v) == 1)
		g_optAlarmCarGlow = v != 0;
	else if (!_stricmp(key, "client_alarm_car_glow_range") && sscanf(value, "%d", &v) == 1)
		g_optAlarmCarGlowRange = (v == 1000 || v == 1500 || v == 2500 || v == 3000) ? v : 2000;
	else if (!_stricmp(key, "client_alarm_car_glow_color") && sscanf(value, "%d", &v) == 1)
		g_optAlarmCarGlowColor = AcidOutlineNormColor(v);
	else if (!_stricmp(key, "supply_scan") && sscanf(value, "%d", &v) == 1)
		g_optSupplyScan = v != 0;
	else if (!_stricmp(key, "supply_scan_sound") && sscanf(value, "%d", &v) == 1)
		g_optSupplyScanSound = v != 0;
	else if (!_stricmp(key, "supply_scan_fx") && sscanf(value, "%d", &v) == 1)
		g_optSupplyScanFx = v != 0;
	else if (!_stricmp(key, "supply_scan_radius") && sscanf(value, "%d", &v) == 1)
		g_supplyScanRadius = v < 400 ? 400 : v > 3200 ? 3200 : v;
	else if (!_stricmp(key, "supply_scan_seconds") && sscanf(value, "%d", &v) == 1)
		g_supplyScanHoldSec = v < 1 ? 1 : v > 15 ? 15 : v;
	else if (!_stricmp(key, "supply_scan_limit") && sscanf(value, "%d", &v) == 1)
		g_supplyScanSlotLimit = v < kSupplyScanSlotMin ? kSupplyScanSlotMin : v > kSupplyScanSlotMax ? kSupplyScanSlotMax : v;
	else if (!_stricmp(key, "supply_scan_kinds"))
		g_supplyScanFilter = _strtoui64(value, nullptr, 16) & ((1ull << kSupplyScanKindCount) - 1ull);
	else if (!_stricmp(key, "supply_scan_hud_offset_x") && sscanf(value, "%d", &v) == 1)
		g_supplyScanHudOffX = v;
	else if (!_stricmp(key, "supply_scan_hud_offset_y") && sscanf(value, "%d", &v) == 1)
		g_supplyScanHudOffY = v;
	else if (!_stricmp(key, "supply_scan_hud_align") && sscanf(value, "%d", &v) == 1)
		g_supplyScanHudAlign = v;
	else if (!_stricmp(key, "supply_scan_hud_font") && sscanf(value, "%d", &v) == 1)
		g_supplyScanHudFont = v;
	else if (!_stricmp(key, "supply_scan_hud_scale") && sscanf(value, "%d", &v) == 1)
		g_supplyScanHudScale = v;
	else if (!_stricmp(key, "supply_scan_hud_abs") && sscanf(value, "%d", &v) == 1)
		g_supplyScanHudAbs = v != 0;
	else if (!_stricmp(key, "supply_scan_hud") && sscanf(value, "%d", &v) == 1)
		g_optSupplyScanHud = v != 0;
	else if (!_stricmp(key, "supply_scan_cat") && sscanf(value, "%u", &g_supplyScanCatGate) == 1)
		g_supplyScanCatGate &= 0x1Fu;
	else if (!_stricmp(key, "supply_scan_color")
		&& sscanf(value, "%d,%d,%d,%d", &g_supplyScanColor[0], &g_supplyScanColor[1],
			&g_supplyScanColor[2], &g_supplyScanColor[3]) == 4) {
		for (int& color : g_supplyScanColor) color = AcidOutlineNormColor(color);
	}
}

void ScanOutlineSettingsResetDefaults() {
	g_optAlarmCarGlow = false;
	g_optAlarmCarGlowRange = 2000;
	g_optAlarmCarGlowColor = 4;
	AlarmCarGlowClear(false);
}

struct ScanOutlineSettingsReg {
	ScanOutlineSettingsReg() {
		SkeetoSettingsRegister({ "scan_outline", &ScanOutlineSettingsSave, &ScanOutlineSettingsLoad });
	}
};
static ScanOutlineSettingsReg g_scanOutlineSettingsReg;