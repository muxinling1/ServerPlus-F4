#include "settings/skeeto_memory_si_settings.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include <cstdio>
#include <cstring>

bool g_optMemoryHud = false;
bool g_memoryHudTexture = false;
bool g_memoryHudAbs = false;
int g_memoryHudAlign = 0;
int g_memoryHudOffX = 24;
int g_memoryHudOffY = 168;
int g_memoryHudFont = 18;
int g_memoryHudScale = 100;
int g_memoryHudStyle = 1; // 0 full card, 1 compact rows
int g_memoryHudInfo = 1; // 0 basic DC/AV/ENTS, 1 detailed information
int g_memoryHudLayoutFont = 18;

BossPresenceSettings g_bossPresence;
bool g_optSiPresenceTotal = false;
bool g_optSiPresenceSmoker = false;
bool g_optSiPresenceCommon = false;
bool g_siPresenceHudAbs = false;
int g_siPresenceHudAlign = 4;
int g_siPresenceHudOffX = 0;
int g_siPresenceHudOffY = 86;
int g_siPresenceHudFont = 18;
int g_siPresenceHudScale = 100;
int g_siPresenceHudLayoutFont = 18;

void ClampMemoryHud() {
	if (g_memoryHudAlign < 0) g_memoryHudAlign = 0;
	if (g_memoryHudAlign > 3) g_memoryHudAlign = 3;
	ClampHudAbsCoord(g_memoryHudAbs, &g_memoryHudOffX, &g_memoryHudOffY, 0, 600);
	HudClampFont(&g_memoryHudFont);
	g_memoryHudScale = HudClampScale(g_memoryHudScale);
	g_memoryHudStyle = g_memoryHudStyle ? 1 : 0;
}

void ClampSiPresenceHud() {
	auto& boss = g_bossPresence;
	ClampHudAbsCoord(boss.absolute, &boss.x, &boss.y, -400, 600);
	HudClampFont(&boss.font);
	boss.scale = HudClampScale(boss.scale);
	if (g_siPresenceHudAlign < 0) g_siPresenceHudAlign = 0;
	if (g_siPresenceHudAlign > 5) g_siPresenceHudAlign = 5;
	ClampHudAbsCoord(g_siPresenceHudAbs, &g_siPresenceHudOffX, &g_siPresenceHudOffY, -400, 600);
	HudClampFont(&g_siPresenceHudFont);
	g_siPresenceHudScale = HudClampScale(g_siPresenceHudScale);
}

static unsigned g_memoryHudLoadKeys = 0;

void MemoryHudSettingsResetDefaults() {
	g_memoryHudTexture = false;
	g_optMemoryHud = false;
	g_memoryHudInfo = 1;
	g_memoryHudAlign = 0;
	g_memoryHudAbs = false;
	g_memoryHudOffX = 24;
	g_memoryHudOffY = 168;
	g_memoryHudFont = 18;
	g_memoryHudScale = 100;
	g_memoryHudStyle = 1;
	g_memoryHudLoadKeys = 0;
}

void SiPresenceHudSettingsResetDefaults() {
	g_bossPresence = {};
	g_optSiPresenceTotal = false;
	g_optSiPresenceSmoker = false;
	g_optSiPresenceCommon = false;
	g_siPresenceHudAlign = 4;
	g_siPresenceHudAbs = false;
	g_siPresenceHudOffX = 0;
	g_siPresenceHudOffY = 86;
	g_siPresenceHudFont = 18;
	g_siPresenceHudScale = 100;
	g_siPresenceHudLayoutFont = 18;
}

static void MemoryHudSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"memory_hud=%d\n"
		"memory_hud_abs=%d\n"
		"memory_hud_align=%d\n"
		"memory_hud_offset_x=%d\n"
		"memory_hud_offset_y=%d\n"
		"memory_hud_font=%d\n"
		"memory_hud_scale=%d\n"
		"memory_hud_style=%d\n"
		"memory_hud_info=%d\n"
		"memory_hud_texture=%d\n",
		g_optMemoryHud ? 1 : 0,
		g_memoryHudAbs ? 1 : 0,
		g_memoryHudAlign,
		g_memoryHudOffX,
		g_memoryHudOffY,
		g_memoryHudFont,
		g_memoryHudScale,
		g_memoryHudStyle,
		g_memoryHudInfo ? 1 : 0, g_memoryHudTexture ? 1 : 0);
}
bool MemoryHudLoadSetting(const char* line, unsigned* currentKeys) {
	char key[64]{};
	int value = 0;
	if (sscanf(line, "%63[^=]=%d", key, &value) != 2) return false;
	if (!strcmp(key, "memory_hud_texture")) {
		g_memoryHudTexture = value != 0;
		return true;
	}
	const bool legacy = !strncmp(key, "l4n_usage_hud", 13);
	char normalized[64]{};
	if (legacy) snprintf(normalized, sizeof(normalized), "memory_hud%s", key + 13);
	else strcpy_s(normalized, key);
	static const char* keys[] = { "memory_hud", "memory_hud_abs", "memory_hud_align",
		"memory_hud_offset_x", "memory_hud_offset_y", "memory_hud_font",
		"memory_hud_scale", "memory_hud_style", "memory_hud_info" };
	for (unsigned i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
		if (strcmp(normalized, keys[i]) || (legacy && i == 8)) continue;
		const unsigned bit = 1u << i;
		if (legacy && (*currentKeys & bit)) return true;
		if (!legacy) *currentKeys |= bit;
		switch (i) {
		case 0: g_optMemoryHud = value != 0; break;
		case 1: g_memoryHudAbs = value != 0; break;
		case 2: g_memoryHudAlign = value; break;
		case 3: g_memoryHudOffX = value; break;
		case 4: g_memoryHudOffY = value; break;
		case 5: g_memoryHudFont = value; break;
		case 6: g_memoryHudScale = value; break;
		case 7: g_memoryHudStyle = value != 0; break;
		case 8: g_memoryHudInfo = value != 0; break;
		}
		return true;
	}
	return false;
}

static void MemoryHudSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	char line[128];
	snprintf(line, sizeof(line), "%s=%s", key, value);
	MemoryHudLoadSetting(line, &g_memoryHudLoadKeys);
}

static void SiPresenceSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"si_presence_hud_boss_tank=%d\n"
		"si_presence_hud_boss_witch=%d\n"
		"si_presence_hud_boss_absolute=%d\n"
		"si_presence_hud_boss_x=%d\n"
		"si_presence_hud_boss_y=%d\n"
		"si_presence_hud_boss_font=%d\n"
		"si_presence_hud_boss_scale=%d\n"
		"si_presence_hud_total=%d\n"
		"si_presence_hud_smoker=%d\n"
		"si_presence_hud_common=%d\n"
		"si_presence_hud_abs=%d\n"
		"si_presence_hud_align=%d\n"
		"si_presence_hud_offset_x=%d\n"
		"si_presence_hud_offset_y=%d\n"
		"si_presence_hud_font=%d\n"
		"si_presence_hud_scale=%d\n",
		g_bossPresence.tank, g_bossPresence.witch, g_bossPresence.absolute,
		g_bossPresence.x, g_bossPresence.y, g_bossPresence.font, g_bossPresence.scale,
		g_optSiPresenceTotal ? 1 : 0,
		g_optSiPresenceSmoker ? 1 : 0,
		g_optSiPresenceCommon ? 1 : 0,
		g_siPresenceHudAbs ? 1 : 0,
		g_siPresenceHudAlign,
		g_siPresenceHudOffX,
		g_siPresenceHudOffY,
		g_siPresenceHudFont,
		g_siPresenceHudScale);
}
bool SiPresenceHudLoadSetting(const char* line) {
	int v = 0;
	if (sscanf(line, "si_presence_hud_boss_tank=%d", &v) == 1) { g_bossPresence.tank = v != 0; return true; }
	if (sscanf(line, "si_presence_hud_boss_witch=%d", &v) == 1) { g_bossPresence.witch = v != 0; return true; }
	if (sscanf(line, "si_presence_hud_boss_absolute=%d", &v) == 1) { g_bossPresence.absolute = v != 0; return true; }
	if (sscanf(line, "si_presence_hud_boss_x=%d", &v) == 1) { g_bossPresence.x = v; return true; }
	if (sscanf(line, "si_presence_hud_boss_y=%d", &v) == 1) { g_bossPresence.y = v; return true; }
	if (sscanf(line, "si_presence_hud_boss_font=%d", &v) == 1) { g_bossPresence.font = v; return true; }
	if (sscanf(line, "si_presence_hud_boss_scale=%d", &v) == 1) { g_bossPresence.scale = v; return true; }
	if (sscanf(line, "si_presence_hud_total=%d", &v) == 1) {
		g_optSiPresenceTotal = v != 0;
		return true;
	}
	if (sscanf(line, "si_presence_hud_smoker=%d", &v) == 1) {
		g_optSiPresenceSmoker = v != 0;
		return true;
	}
	if (sscanf(line, "si_presence_hud_common=%d", &v) == 1) {
		g_optSiPresenceCommon = v != 0;
		return true;
	}
	if (sscanf(line, "si_presence_hud_abs=%d", &v) == 1) {
		g_siPresenceHudAbs = v != 0;
		return true;
	}
	if (sscanf(line, "si_presence_hud_align=%d", &v) == 1) {
		g_siPresenceHudAlign = v;
		return true;
	}
	if (sscanf(line, "si_presence_hud_offset_x=%d", &v) == 1) {
		g_siPresenceHudOffX = v;
		return true;
	}
	if (sscanf(line, "si_presence_hud_offset_y=%d", &v) == 1) {
		g_siPresenceHudOffY = v;
		return true;
	}
	if (sscanf(line, "si_presence_hud_font=%d", &v) == 1) {
		g_siPresenceHudFont = v;
		return true;
	}
	if (sscanf(line, "si_presence_hud_scale=%d", &v) == 1) {
		g_siPresenceHudScale = v;
		return true;
	}
	return false;
}

static void SiPresenceSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	char line[160];
	snprintf(line, sizeof(line), "%s=%s", key, value);
	SiPresenceHudLoadSetting(line);
}

struct MemorySiPresenceSettingsReg {
	MemorySiPresenceSettingsReg() {
		SkeetoSettingsRegister({ "memory_hud", &MemoryHudSettingsSave, &MemoryHudSettingsLoad, &MemoryHudSettingsResetDefaults });
		SkeetoSettingsRegister({ "si_presence_hud", &SiPresenceSettingsSave, &SiPresenceSettingsLoad, &SiPresenceHudSettingsResetDefaults });
	}
};
static MemorySiPresenceSettingsReg g_memorySiPresenceSettingsReg;
