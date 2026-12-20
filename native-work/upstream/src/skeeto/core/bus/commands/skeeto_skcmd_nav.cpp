#include "bus/commands/skeeto_skcmd_helpers.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/commands/skeeto_skcmd_nav_bus_externs.h"
#include "navigation/skeeto_navigation.h"
#include "menu/pages/skeeto_supply_radar_menu.h"
#include <Windows.h>
#include <cstdio>
#include <cstring>

inline int SkCmdArgC(const int* cmd) { return CmdArgC(cmd); }
inline const char* SkCmdArg(const int* cmd, int i) { return CmdArg(cmd, i); }

void SkCmd_Navigation(int* cmd) {
	bool enabled = false;
	if (!SkCmdToggleOrSet(cmd, skeeto_nav::Enabled(), &enabled)) {
		ConEcho("usage: skeeto_nav [0|1]");
		return;
	}
	skeeto_nav::Set(0, enabled ? 1 : 0);
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	MenuMarkDirty();
	ConEcho(enabled ? "[Skeeto] Minimap: ON" : "[Skeeto] Minimap: OFF");
}
void SkCmd_SupplyRadar(int* cmd) {
	if (CmdArgC(cmd) == 2 && !_stricmp(CmdArg(cmd, 1), "status")) { RadarConsoleStatus(); return; }
	bool enabled = false;
	if (!SkCmdToggleOrSet(cmd, g_optSupplyRadar, &enabled)) {
		ConEcho("usage: skeeto_supply_radar [0|1|status]"); return;
	}
	skeeto_nav::RadarSet(0, enabled ? 1 : 0);
	RadarMenuChanged(); RadarConsoleStatus();
}
void SkCmd_SupplyRadarEdit(int* cmd) {
	if (CmdArgC(cmd) != 2) { ConEcho("usage: skeeto_supply_radar_edit <label 1..34>"); return; }
	const char* argument = CmdArg(cmd, 1);
	char* tail = nullptr;
	const long label = strtol(argument, &tail, 10);
	if (!argument[0] || !tail || *tail || label < 1 || label >= skeeto_nav::kRadarLabelCount
		|| !g_optSupplyRadar || !RadarMenuItemEnabled((unsigned)label)) {
		ConEcho("Supply radar edit requires the radar, category and a supported item to be enabled"); return;
	}
	g_radarEditRequest.store((int)label, std::memory_order_release);
	ConEcho("Close the console to edit the supply radar layout; changes apply and save instantly, Enter/Esc exits");
}
void SkCmd_NavigationReload(int*) {
	if (!skeeto_nav::Active()) {
		ConEcho("[Skeeto] Minimap and world-route guidance are disabled");
		return;
	}
	skeeto_nav::Reload();
	ConEcho("[Skeeto] Navigation NAV reload requested");
}
bool SkCmdParseNavigationGoal(const char* token, int* value) {
	if (!token || !token[0] || !value) return false;
	if (!_stricmp(token, "auto") || !strcmp(token, "0")) {
		*value = 0;
		return true;
	}
	int parsed = 0;
	for (const char* p = token; *p; ++p) {
		if (*p < '0' || *p > '9') return false;
		parsed = parsed * 10 + (*p - '0');
		if (parsed > 16) return false;
	}
	if (parsed < 1) return false;
	*value = parsed;
	return true;
}
void SkCmd_NavigationGoal(int* cmd) {
	const unsigned count = skeeto_nav::GoalCount();
	const int argc = CmdArgC(cmd);
	int value = 0;
	if (argc == 1) {
		if (!count) {
			ConEcho("[Skeeto] No safehouse candidates are loaded");
			return;
		}
		const int current = skeeto_nav::Get(9);
		value = current >= (int)count ? 0 : current + 1;
	} else if (argc != 2 || !SkCmdParseNavigationGoal(CmdArg(cmd, 1), &value)) {
		ConEcho("usage: skeeto_nav_goal [auto|1..N] (no argument cycles candidates)");
		return;
	}
	if (value > 0 && (unsigned)value > count) {
		ConEcho("[Skeeto] Candidate is not available on this map");
		return;
	}
	skeeto_nav::Set(9, value);
	RequestDeferredSettingsSave(GetTickCount() + 400u);
	MenuMarkDirty();
	if (value == 0)
		ConEcho("[Skeeto] Safehouse selection: Auto");
	else {
		char status[96]{};
		snprintf(status, sizeof(status), "[Skeeto] Safehouse candidate: %d/%u", value, count);
		ConEcho(status);
	}
}
void SkCmd_UiReload(int*) {
	g_sktUiReloadRequest = true;
}
void SkCmd_UiVideomodeReload(int*) {
	g_sktUiVideoRequest = true;
}
void SkCmd_SupplyScan(int*) {
	if (!g_optSupplyScan) return;
	g_supplyScanArm = true;
}
