#include "tab/skeeto_tab_board_state.h"

#include "bus/skeeto_host.h"
#include "settings/skeeto_settings_registry.h"
#include "tab/skeeto_tab_input.h"

#include <cstdio>

static constexpr TabBoardDisplaySettings kDisplayDefaults{
	100, true, true, 16, {0, 85, 0, 0, 1, true, 12, 15, 21}
};
static TabBoardDisplaySettings g_display = kDisplayDefaults;
static bool g_tbCkptSubtractBase = false;

TabBoardDisplaySettings& TabBoardDisplay() { return g_display; }
const PanelStyle& TabBoardDefaultStyle() { return kDisplayDefaults.style; }

void TabBoardResetSettings() {
	TabBoardResetInputDefaults();
	g_display = kDisplayDefaults;
}

bool TabBoardLoadSetting(const char* line) {
	int v = 0;
	if (TabBoardLoadInputSetting(line)) return true;
	if (sscanf(line, "tab_board_scale=%d", &v) == 1) { g_display.scale = HudClampScale(v); return true; }
	if (sscanf(line, "tab_board_res_scale=%d", &v) == 1) { g_display.resolutionScale = v != 0; return true; }
	if (sscanf(line, "tab_board_alpha=%d", &v) == 1) { g_display.style.alpha = v < 60 ? 60 : (v > 100 ? 100 : (v / 10) * 10); return true; }
	if (PanelStyleLoadLine(line, "tab_board_style_", &g_display.style)) return true;
	if (sscanf(line, "tab_board_si_status=%d", &v) == 1) { g_display.showSpecialStatus = v != 0; return true; }
	if (sscanf(line, "tab_board_max_rows=%d", &v) == 1) {
		g_display.maxRows = v <= 8 ? 8 : (v <= 12 ? 12 : (v <= 16 ? 16 : (v <= 24 ? 24 : 32)));
		return true;
	}
	return false;
}

void TabBoardSaveSettings(FILE* f) {
	fprintf(f, "tab_board=%d\ntab_board_scale=%d\ntab_board_res_scale=%d\ntab_board_alpha=%d\ntab_board_double_ms=%d\n",
		TabBoardEnabled() ? 1 : 0, g_display.scale, g_display.resolutionScale ? 1 : 0,
		g_display.style.alpha, TabBoardDoubleTapMs());
	fprintf(f, "tab_board_si_status=%d\ntab_board_max_rows=%d\n", g_display.showSpecialStatus ? 1 : 0, g_display.maxRows);
	PanelStyleSave(f, "tab_board_style_", g_display.style);
}

static void TabBoardSettingsLoad(const char* key, const char* value) {
	if (!key || !key[0] || !value) return;
	if (strncmp(key, "tab_board", 9) != 0) return;
	char line[384];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	TabBoardLoadSetting(line);
}

struct TabBoardSettingsReg {
	TabBoardSettingsReg() {
		SkeetoSettingsRegister({ "tab_board", &TabBoardSaveSettings, &TabBoardSettingsLoad, &TabBoardResetSettings });
	}
};
static TabBoardSettingsReg g_tabBoardSettingsReg;

struct TabKillRec { int userid; int ci; int si; int sk; int ciBase; int siBase; bool ckptArmed; };
static TabKillRec g_tbKills[64];
static int g_tbKillN = 0;

void TabBoardKillsClear() { g_tbKillN = 0; }
// kind: 0 common, 1 special, 2 survivor (killed by an infected player)
void TabBoardRecordKill(int uid, int kind) {
	if (uid <= 0) return;
	int n = g_tbKillN;
	if (n < 0 || n > 64) n = 0;
	int i = 0;
	for (; i < n; ++i)
		if (g_tbKills[i].userid == uid) break;
	if (i == n) {
		if (n >= 64) return;
		g_tbKills[n] = TabKillRec{ uid, 0, 0, 0, 0, 0, false };
		g_tbKillN = n + 1;
	}
	if (kind == 1) ++g_tbKills[i].si;
	else if (kind == 2) ++g_tbKills[i].sk;
	else ++g_tbKills[i].ci;
}

void TabBoardUndoCommonKill(int uid) {
	if (uid <= 0) return;
	int n = g_tbKillN;
	if (n < 0 || n > 64) n = 0;
	for (int i = 0; i < n; ++i) {
		if (g_tbKills[i].userid != uid) continue;
		if (g_tbKills[i].ci > 0) --g_tbKills[i].ci;
		return;
	}
}

void TabBoardKillsFor(int uid, int* ci, int* si, int* sk) {
	*ci = 0;
	*si = 0;
	*sk = 0;
	int n = g_tbKillN;
	if (n < 0 || n > 64) n = 0;
	for (int i = 0; i < n; ++i) {
		if (g_tbKills[i].userid == uid) {
			*ci = g_tbKills[i].ci;
			*si = g_tbKills[i].si;
			*sk = g_tbKills[i].sk;
			return;
		}
	}
}

void TabBoardResetCheckpointKills(bool subtractBase) {
	TabBoardKillsClear();
	g_tbCkptSubtractBase = subtractBase;
}

void TabBoardSampleCheckpointKills(int uid, int ci, int si) {
	int n = g_tbKillN;
	if (n < 0 || n > 64) n = 0;
	int slot = -1;
	for (int j = 0; j < n; ++j) {
		if (g_tbKills[j].userid == uid) { slot = j; break; }
	}
	if (slot < 0) {
		if (n >= 64 || (ci <= 0 && si <= 0)) return;
		g_tbKills[n] = TabKillRec{ uid, 0, 0, 0, 0, 0, false };
		slot = n;
		g_tbKillN = n + 1;
	}
	TabKillRec& rec = g_tbKills[slot];
	if (!rec.ckptArmed) {
		if (g_tbCkptSubtractBase) {
			rec.ciBase = ci;
			rec.siBase = si;
		} else {
			rec.ciBase = 0;
			rec.siBase = 0;
		}
		rec.ckptArmed = true;
	} else if (ci < rec.ciBase || si < rec.siBase) {
		// Engine dropped leftover totals mid-attempt — rebase independently.
		if (ci < rec.ciBase) rec.ciBase = ci;
		if (si < rec.siBase) rec.siBase = si;
	}
	rec.ci = ci - rec.ciBase;
	rec.si = si - rec.siBase;
}
