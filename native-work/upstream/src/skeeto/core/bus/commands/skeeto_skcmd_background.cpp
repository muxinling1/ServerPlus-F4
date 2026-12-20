#include "bus/commands/skeeto_skcmd_helpers.h"
#include "bus/commands/skeeto_skcmd_background_bus_externs.h"
#include "platform/skeeto_background.h"
#include "platform/skeeto_background_externs.h"
#include "settings/skeeto_settings_file_save.h"
#include <Windows.h>
#include <atomic>
#include <cstring>

inline int SkCmdArgC(const int* cmd) { return CmdArgC(cmd); }
inline const char* SkCmdArg(const int* cmd, int i) { return CmdArg(cmd, i); }

#include "clientux/loading/skeeto_fastload_game_pump.h"

void SkCmd_FastLoad(int* cmd) {
	const int argc = CmdArgC(cmd);
	int mask = 0;
	if (argc == 2 && SkCmdParseBoundedAt(cmd, 1, 0, 1048575, &mask)) {
		FastLoadSetCommand(mask);
		return;
	}
	if (argc == 1)
		FastLoadOptionCommand(nullptr, nullptr);
	else if (argc >= 2 && argc <= 3
		&& FastLoadOptionCommand(CmdArg(cmd, 1), argc == 3 ? CmdArg(cmd, 2) : nullptr))
		return;
	ConEcho("Usage: skeeto_fast_load [<name> [on|off] | <mask 0-1048575>]. Run without arguments to list current settings and mask bits.");
}
void SkCmd_LoadProbe(int* cmd) {
	const char* arg = CmdArgC(cmd) == 2 ? CmdArg(cmd, 1) : "status";
	if (CmdArgC(cmd) > 2) { ConEcho("usage: skeeto_load_probe [0|1|reset|status]"); return; }
	if (!strcmp(arg, "0")) FastLoadOptionCommand("measure", "off");
	else if (!strcmp(arg, "1")) FastLoadOptionCommand("measure", "on");
	else if (!strcmp(arg, "reset")) FastLoadRequestProbe(FastLoadProbeRequest::Reset, true);
	else if (!strcmp(arg, "status")) FastLoadRequestProbe(FastLoadProbeRequest::Report, true);
	else ConEcho("usage: skeeto_load_probe [0|1|reset|status]");
}
void SkCmd_BackgroundPause(int* cmd) {
	int value=2;
	if(CmdArgC(cmd)>2||(CmdArgC(cmd)>1&&!SkCmdParseBoundedAt(cmd,1,0,1,&value))){ConEcho("[Skeeto] Usage: skeeto_background_pause [0|1] (no argument: toggle)");return;}
	g_backgroundPauseRequest.store(value,std::memory_order_release);
}
void SkCmd_BackgroundToggle(int*) {
	g_optBackgroundEngine = !g_optBackgroundEngine;
	BackgroundApplyConfig();
	if (g_optBackgroundEngine
		&& g_backgroundCoreInitialized.load(std::memory_order_acquire)
		&& !g_backgroundShutdownPending.load(std::memory_order_acquire)
		&& SkeetoBackgroundCount() <= 0)
		SkeetoBackgroundScan();
	SaveSettings();
	ConEcho(g_optBackgroundEngine
		? "[Skeeto] Background Engine: ON"
		: "[Skeeto] Background Engine: OFF");
}
void SkCmd_BackgroundReload(int*) {
	if (!g_optBackgroundEngine
		|| !g_backgroundCoreInitialized.load(std::memory_order_acquire)
		|| g_backgroundShutdownPending.load(std::memory_order_acquire)) {
		ConEcho("[Skeeto] Background Engine is OFF. Enable it before scanning.");
		return;
	}
	const bool ok = SkeetoBackgroundReload();
	const char* current = SkeetoBackgroundCurrentId();
	strncpy(g_backgroundId, current ? current : "", sizeof(g_backgroundId) - 1);
	g_backgroundId[sizeof(g_backgroundId) - 1] = 0;
	SaveSettings();
	char out[128]{};
	snprintf(out, sizeof(out), "[Skeeto] Background scan: %d asset(s)%s",
		SkeetoBackgroundCount(), ok ? "" : " (none)");
	ConEcho(out);
}
void SkCmd_BackgroundNext(int*) {
	if (!g_optBackgroundEngine
		|| !g_backgroundCoreInitialized.load(std::memory_order_acquire)
		|| g_backgroundShutdownPending.load(std::memory_order_acquire)) {
		ConEcho("[Skeeto] Background Engine is OFF. Enable it before selecting assets.");
		return;
	}
	if (!SkeetoBackgroundNext()) {
		ConEcho("[Skeeto] No background assets found. Use skeeto_background_reload after installing one.");
		return;
	}
	const char* current = SkeetoBackgroundCurrentId();
	strncpy(g_backgroundId, current ? current : "", sizeof(g_backgroundId) - 1);
	g_backgroundId[sizeof(g_backgroundId) - 1] = 0;
	SaveSettings();
	char out[192]{};
	snprintf(out, sizeof(out), "[Skeeto] Background: %s", SkeetoBackgroundCurrentName());
	ConEcho(out);
}
