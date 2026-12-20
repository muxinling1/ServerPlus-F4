#include "bus/commands/skeeto_skcmd_helpers.h"
#include "bus/commands/skeeto_skcmd_cfg_bus_externs.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "settings/skeeto_settings_file_save.h"
#include <cstdio>
#include <cstring>

inline int SkCmdArgC(const int* cmd) { return CmdArgC(cmd); }
inline const char* SkCmdArg(const int* cmd, int i) { return CmdArg(cmd, i); }

void SkCmd_CfgStatus() {
	char line[280]{};
	snprintf(line, sizeof(line),
		"[Skeeto] Config Override: %s  preset=%s  files=%d  restore=%s",
		g_optCfgOverride ? "ON" : "OFF",
		g_cfgOverridePreset[0] ? g_cfgOverridePreset : "(none)",
		g_cfgOvPresetCount,
		g_optCfgOverrideRestore ? "ON" : "OFF");
	ConEcho(line);
}
void SkCmd_Cfg(int* cmd) {
	if (g_cfgOvNeedScan) CfgOvMenuScanPresets();
	const int argc = CmdArgC(cmd);
	if (argc < 2) {
		SkCmd_CfgStatus();
		ConEcho("[Skeeto] skt_cfg on|off|list|next|prev|apply|reload|set <name>");
		ConEcho("[Skeeto] bind helpers: skt_cfg_next / skt_cfg_prev / skt_cfg_apply");
		return;
	}
	const char* a = CmdArg(cmd, 1);
	if (!_stricmp(a, "on") || !_stricmp(a, "1")) {
		g_optCfgOverride = true;
		CfgOvMenuLoadCurrent();
		CfgOvMenuApply(false);
		SaveSettings();
		SkCmd_CfgStatus();
		return;
	}
	if (!_stricmp(a, "off") || !_stricmp(a, "0")) {
		g_optCfgOverride = false;
		if (g_optCfgOverrideRestore)
			CfgOvMenuRestoreTouched();
		else
			g_cfgOvTouchedCount = 0;
		SaveSettings();
		SkCmd_CfgStatus();
		return;
	}
	if (!_stricmp(a, "list")) {
		if (g_cfgOvPresetCount <= 0) {
			ConEcho("[Skeeto] no left4dead2/cfg/skeeto_*.cfg found");
			return;
		}
		for (int i = 0; i < g_cfgOvPresetCount; ++i) {
			char line[160]{};
			snprintf(line, sizeof(line), "  %s%s",
				g_cfgOvPresets[i],
				(i == g_cfgOvPresetIdx) ? "  <--" : "");
			ConEcho(line);
		}
		return;
	}
	if (!_stricmp(a, "next")) {
		if (!CfgOvMenuCycle(1, true)) {
			ConEcho("[Skeeto] skt_cfg next: no presets");
			return;
		}
		SaveSettings();
		SkCmd_CfgStatus();
		return;
	}
	if (!_stricmp(a, "prev")) {
		if (!CfgOvMenuCycle(-1, true)) {
			ConEcho("[Skeeto] skt_cfg prev: no presets");
			return;
		}
		SaveSettings();
		SkCmd_CfgStatus();
		return;
	}
	if (!_stricmp(a, "apply") || !_stricmp(a, "exec")) {
		if (!g_cfgOverridePreset[0]) {
			ConEcho("[Skeeto] skt_cfg apply: no preset");
			return;
		}
		g_optCfgOverride = true;
		CfgOvMenuApply(false);
		SaveSettings();
		SkCmd_CfgStatus();
		return;
	}
	if (!_stricmp(a, "reload")) {
		g_cfgOvNeedScan = true;
		CfgOvMenuScanPresets();
		CfgOvMenuLoadCurrent();
		if (g_optCfgOverride) CfgOvMenuApply(false);
		SaveSettings();
		SkCmd_CfgStatus();
		return;
	}
	if (!_stricmp(a, "set") && argc >= 3) {
		if (!CfgOvMenuSetById(CmdArg(cmd, 2), true)) {
			ConEcho("[Skeeto] skt_cfg set: preset not found");
			return;
		}
		SaveSettings();
		SkCmd_CfgStatus();
		return;
	}
	ConEcho("[Skeeto] skt_cfg on|off|list|next|prev|apply|reload|set <name>");
}
void SkCmd_CfgNext(int*) {
	if (!CfgOvMenuCycle(1, true)) {
		ConEcho("[Skeeto] skt_cfg_next: no presets");
		return;
	}
	SaveSettings();
	SkCmd_CfgStatus();
}
void SkCmd_CfgPrev(int*) {
	if (!CfgOvMenuCycle(-1, true)) {
		ConEcho("[Skeeto] skt_cfg_prev: no presets");
		return;
	}
	SaveSettings();
	SkCmd_CfgStatus();
}
void SkCmd_CfgApply(int*) {
	if (g_cfgOvNeedScan) CfgOvMenuScanPresets();
	if (!g_cfgOverridePreset[0]) {
		ConEcho("[Skeeto] skt_cfg_apply: no preset");
		return;
	}
	g_optCfgOverride = true;
	CfgOvMenuApply(false);
	SaveSettings();
	SkCmd_CfgStatus();
}
