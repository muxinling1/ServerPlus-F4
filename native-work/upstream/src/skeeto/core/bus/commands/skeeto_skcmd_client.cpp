#include "bus/commands/skeeto_skcmd_helpers.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/commands/skeeto_skcmd_client_bus_externs.h"
#include "clientux/scan/skeeto_acid_outline.h"
#include "hud/satellite/skeeto_stock_hud.h"
#include "view/skeeto_xhair_runtime.h"
#include <Windows.h>
#include <cstdio>
#include <cstring>

inline int SkCmdArgC(const int* cmd) { return CmdArgC(cmd); }
inline const char* SkCmdArg(const int* cmd, int i) { return CmdArg(cmd, i); }

bool LocalBugTeleport();

static void SkCmd_SetClientOption(int* cmd, bool* option, const char* name) {
	bool value = false;
	if (CmdArgC(cmd) > 2 || !SkCmdToggleOrSet(cmd, *option, &value)) {
		char text[128]{};
		snprintf(text, sizeof(text), "usage: %s [0|1]", name);
		ConEcho(text);
		return;
	}
	*option = value;
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	MenuMarkDirty();
	char done[128]{};
	snprintf(done, sizeof(done), "[Skeeto] %s: %s", name, value ? "ON" : "OFF");
	ConEcho(done);
}

void SkCmd_HudToggle(int* cmd) {
	bool value = false;
	if (!SkCmdToggleOrSet(cmd, g_optHideAllCustomHud, &value)) {
		ConEcho("usage: skeeto_hud_toggle [0|1]");
		return;
	}
	g_optHideAllCustomHud = value;
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	MenuMarkDirty();
	ConEcho(value ? "[Skeeto] Custom HUD: HIDDEN" : "[Skeeto] Custom HUD: SHOWN");
}
void SkCmd_EmsHudToggle(int* cmd) {
	bool hidden = false;
	if (CmdArgC(cmd) > 2 || !SkCmdToggleOrSet(cmd, HudHideOptions().script, &hidden)) {
		ConEcho("usage: skeeto_ems_hud_toggle [0|1]");
		return;
	}
	if (HudHideSetScriptHidden(hidden)) {
		RequestDeferredSettingsSave(GetTickCount() + 400u);
		MenuMarkDirty();
	}
	ConEcho(hidden ? "[Skeeto] EMS script HUD: HIDDEN" : "[Skeeto] EMS script HUD: SHOWN");
}

void SkCmd_HudPause(int* cmd) {
    bool value=false;if(!SkCmdToggleOrSet(cmd,g_optPauseSampling,&value)){ConEcho("usage: skeeto_hud_pause [0|1]");return;}
    g_optPauseSampling=value;RequestDeferredSettingsSave(GetTickCount()+400u);MenuMarkDirty();
}
void SkCmd_BugToggle(int* cmd) {
	if (!ListenDetectHost()) {
		ConEcho("[Skeeto] skeeto_bug_toggle only works on your own listen server.");
		return;
	}
	SkCmd_SetClientOption(cmd, &g_optLocalBug, "skeeto_bug_toggle");
}
void SkCmd_BugTeleport(int*) {
	if (!ListenDetectHost()) {
		ConEcho("[Skeeto] skeeto_bug_teleport only works on your own listen server.");
		return;
	}
	if (!g_optLocalBug) {
		ConEcho("[Skeeto] Turn on invincible bug spots first.");
		return;
	}
	if (!LocalBugTeleport())
		ConEcho("[Skeeto] No invincible bug spot yet.");
}
void SkCmd_AcidOutlineToggle(int* cmd) {
	if (CmdArgC(cmd) > 2) {
		ConEcho("usage: skeeto_acid_outline_toggle [0|1]");
		return;
	}
	bool value = false;
	if (!SkCmdToggleOrSet(cmd, g_optClientAcidOutline, &value)) {
		ConEcho("usage: skeeto_acid_outline_toggle [0|1]");
		return;
	}
	if (AcidOutlineSetEnabled(value)) {
		RequestDeferredSettingsSave(GetTickCount() + 400u);
		MenuMarkDirty();
	}
	ConEcho(value
		? "[Skeeto] Acid outline estimate: ON"
		: "[Skeeto] Acid outline estimate: OFF");
}
void SkCmd_TankPropOutline(int* cmd) { SkCmd_SetClientOption(cmd, &g_optCampaignTankPropOutline, "skeeto_tank_prop_outline"); }
void SkCmd_TankBodyOutline(int* cmd) { SkCmd_SetClientOption(cmd, &g_optCampaignTankBodyOutline, "skeeto_tank_outline"); }
void SkCmd_WitchOutline(int* cmd) { SkCmd_SetClientOption(cmd, &g_optCampaignWitchOutline, "skeeto_witch_outline"); }
void SkCmd_LaserOutline(int* cmd) { SkCmd_SetClientOption(cmd, &g_optLaserSightOutline, "skeeto_laser_outline"); }
void SkCmd_InteractScan(int*) {
	if (!g_optInteractScan) return;
	g_interactScanArm = true;
}
void SkCmd_WorldHudToggle(int* cmd) {
	bool value = false;
	if (!SkCmdToggleOrSet(cmd, g_optHideAllWorldHud, &value)) {
		ConEcho("usage: skeeto_world_hud_toggle [0|1]");
		return;
	}
	g_optHideAllWorldHud = value;
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	MenuMarkDirty();
	ConEcho(value ? "[Skeeto] World HUD: HIDDEN" : "[Skeeto] World HUD: SHOWN");
}
void SkCmd_XhairToggle(int* cmd) {
	bool value = false;
	if (!SkCmdToggleOrSet(cmd, g_xhairSettings.hideAll, &value)) {
		ConEcho("usage: skeeto_xhair_toggle [0|1]");
		return;
	}
	g_xhairSettings.hideAll = value;
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	XhairNotifyChanged();
	XhairTick();
	MenuMarkDirty();
	ConEcho(value ? "[Skeeto] Crosshairs: HIDDEN" : "[Skeeto] Crosshairs: SHOWN");
}
void SkCmd_CharacterChangeToggle(int* cmd) {
	bool value = false;
	if (!SkCmdToggleOrSet(cmd, g_optLocalCharChange, &value)) {
		ConEcho("usage: skeeto_character_change [0|1]");
		return;
	}
	LocalPlaySetCharChangeEnabled(value, "char-console");
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	MenuMarkDirty();
	ConEcho(value
		? "[Skeeto] Local character change: ON"
		: "[Skeeto] Local character change: OFF");
}
void SkCmd_Character(int* cmd) {
	if (!g_optLocalCharChange) {
		ConEcho("[Skeeto] Character change is OFF. Enable skeeto_character_change first.");
		return;
	}
	if (!ListenDetectHost() || !EngInGame()) {
		ConEcho("[Skeeto] Character change is only available in a local listen server.");
		return;
	}
	if (CmdArgC(cmd) != 2) {
		ConEcho("usage: skeeto_character <nick|rochelle|coach|ellis|bill|zoey|francis|louis>");
		return;
	}
	const int character = LocalPlayCharacterFromToken(CmdArg(cmd, 1));
	if (character < 0) {
		ConEcho("[Skeeto] Unknown character. Names and one-letter aliases n/r/c/e/b/z/f/l are supported.");
		return;
	}
	LocalPlayQueueCharacter(character);
}
