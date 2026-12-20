#include "settings/skeeto_perf_guard_settings.h"
#include "shared/skeeto_perf_guard_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "hud/satellite/skeeto_cache_offload_hud.h"

#include <cstdio>
#include <cstring>

static int PerfGuardNormalizeMb(int value) {
	return value == 512 || value == 1024 || value == 2048 ? value : 0;
}

static int PerfGuardNormalizeIndex(int value) {
	return value == 32768 || value == 65535 || value == 131072 ? value : 0;
}

static bool PerfGuardKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_strnicmp(key, "client_perf_", 12)) return true;
	if (!_strnicmp(key, "crashguard_", 11)) return true;
	if (!_strnicmp(key, "cache_offload", 13)) return true;
	return !_stricmp(key, "client_auto_clear_datacache");
}

void PerfGuardSettingsResetDefaults() {
	g_optClientAutoClearDatacache = false;
	g_optCrashGuardCacheMb = 0;
	g_optCrashGuardIndexCount = 0;
	g_optCrashGuardAutoClearDecals = false;
	g_optCrashGuardClearDecalsInterval = 60;
	g_crashGuardClearDecalsLastAt = 0;
	g_crashGuardClearDecalsImmediate = false;
	g_optCacheOffload = false;
	CacheOffloadHudResetSettings();
	for (int i = 0; i < kClientPerfGroupCount; ++i) g_optClientPerf[i] = false;
	g_clientPerfDirty = true;
}

void PerfGuardSettingsLoadBegin() {}

static bool PerfGuardLoadSetting(const char* line) {
	if (!line) return false;
	int v = 0;
	if (sscanf(line, "client_perf_particles=%d", &v) == 1) { g_optClientPerf[0] = v != 0; return true; }
	if (sscanf(line, "client_perf_bones=%d", &v) == 1) { g_optClientPerf[1] = v != 0; return true; }
	if (sscanf(line, "client_perf_render=%d", &v) == 1) { g_optClientPerf[2] = v != 0; return true; }
	if (sscanf(line, "client_perf_threads=%d", &v) == 1) return true;
	if (sscanf(line, "client_perf_sound=%d", &v) == 1) { g_optClientPerf[3] = v != 0; return true; }
	if (sscanf(line, "client_perf_listen_net=%d", &v) == 1) { g_optClientPerf[4] = v != 0; return true; }
	if (sscanf(line, "client_auto_clear_datacache=%d", &v) == 1) {
		g_optClientAutoClearDatacache = v != 0;
		return true;
	}
	if (sscanf(line, "crashguard_datacache_mb=%d", &v) == 1) {
		g_optCrashGuardCacheMb = PerfGuardNormalizeMb(v);
		return true;
	}
	if (sscanf(line, "crashguard_index_buffer_size=%d", &v) == 1) {
		g_optCrashGuardIndexCount = PerfGuardNormalizeIndex(v);
		return true;
	}
	if (sscanf(line, "crashguard_auto_clear_decals=%d", &v) == 1) {
		g_optCrashGuardAutoClearDecals = v != 0;
		return true;
	}
	if (sscanf(line, "crashguard_clear_decals_interval=%d", &v) == 1) {
		g_optCrashGuardClearDecalsInterval = (v == 30 || v == 90 || v == 120) ? v : 60;
		return true;
	}
	if (sscanf(line, "cache_offload_enabled=%d", &v) == 1) { g_optCacheOffload = v != 0; return true; }
	if (sscanf(line, "cache_offload_hud=%d", &v) == 1) { g_optCacheOffloadHud = v != 0; return true; }
	if (sscanf(line, "cache_offload_hud_font=%d", &v) == 1) { g_cacheHudFont = v; return true; }
	if (sscanf(line, "cache_offload_hud_scale=%d", &v) == 1) { g_cacheHudScale = v; return true; }
	if (sscanf(line, "cache_offload_hud_align=%d", &v) == 1) { g_cacheHudAlign = v; return true; }
	if (sscanf(line, "cache_offload_hud_abs=%d", &v) == 1) { g_cacheHudAbs = v != 0; return true; }
	if (sscanf(line, "cache_offload_hud_x=%d", &v) == 1) { g_cacheHudOffX = v; return true; }
	if (sscanf(line, "cache_offload_hud_y=%d", &v) == 1) { g_cacheHudOffY = v; return true; }
	return false;
}

static void PerfGuardSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_perf_particles=%d\n", g_optClientPerf[0] ? 1 : 0);
	fprintf(f, "client_perf_bones=%d\n", g_optClientPerf[1] ? 1 : 0);
	fprintf(f, "client_perf_render=%d\n", g_optClientPerf[2] ? 1 : 0);
	fprintf(f, "client_perf_sound=%d\n", g_optClientPerf[3] ? 1 : 0);
	fprintf(f, "client_perf_listen_net=%d\n", g_optClientPerf[4] ? 1 : 0);
	fprintf(f, "client_auto_clear_datacache=%d\n", g_optClientAutoClearDatacache ? 1 : 0);
	fprintf(f, "crashguard_datacache_mb=%d\n", g_optCrashGuardCacheMb);
	fprintf(f, "crashguard_index_buffer_size=%d\n", g_optCrashGuardIndexCount);
	fprintf(f, "crashguard_auto_clear_decals=%d\n", g_optCrashGuardAutoClearDecals ? 1 : 0);
	fprintf(f, "crashguard_clear_decals_interval=%d\n", g_optCrashGuardClearDecalsInterval);
	fprintf(f, "cache_offload_enabled=%d\n", g_optCacheOffload ? 1 : 0);
	fprintf(f, "cache_offload_hud=%d\ncache_offload_hud_font=%d\ncache_offload_hud_scale=%d\n",
		g_optCacheOffloadHud ? 1 : 0, g_cacheHudFont, g_cacheHudScale);
	fprintf(f, "cache_offload_hud_align=%d\ncache_offload_hud_abs=%d\ncache_offload_hud_x=%d\ncache_offload_hud_y=%d\n",
		g_cacheHudAlign, g_cacheHudAbs ? 1 : 0, g_cacheHudOffX, g_cacheHudOffY);
}

static void PerfGuardSettingsLoad(const char* key, const char* value) {
	if (!PerfGuardKeyOwned(key) || !value) return;
	char line[128];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	PerfGuardLoadSetting(line);
}

struct PerfGuardSettingsReg {
	PerfGuardSettingsReg() {
		SkeetoSettingsRegister({ "perf_guard", &PerfGuardSettingsSave, &PerfGuardSettingsLoad });
	}
};
static PerfGuardSettingsReg g_perfGuardSettingsReg;
