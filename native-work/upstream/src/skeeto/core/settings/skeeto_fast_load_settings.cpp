#include "settings/skeeto_fast_load_settings.h"

#include "settings/skeeto_settings_registry.h"

#include <cstring>

FastLoadSettings g_fastLoadSettings;
static bool g_fastLoadAsyncSplitSeen = false;

void FastLoadResetSettings() {
	g_fastLoadSettings = {};
	g_fastLoadAsyncSplitSeen = false;
}

static void FastLoadSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!strcmp(key, "fast_load_master") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.enabled = v != 0;
	else if (!_stricmp(key, "fast_load_repeat_path") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.pathReuse = v != 0;
	else if (!_stricmp(key, "fast_load_vpk_skip") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.vpkSkip = v != 0;
	else if (!_stricmp(key, "fast_load_async") && sscanf(value, "%d", &v) == 1) {
		if (!g_fastLoadAsyncSplitSeen) {
			g_fastLoadSettings.asyncMesh = g_fastLoadSettings.asyncCollide = v != 0;
			g_fastLoadSettings.asyncAnims = false;
		}
	} else if (!_stricmp(key, "fast_load_async_mesh") && sscanf(value, "%d", &v) == 1) {
		g_fastLoadSettings.asyncMesh = v != 0;
		g_fastLoadAsyncSplitSeen = true;
	} else if (!_stricmp(key, "fast_load_async_collide") && sscanf(value, "%d", &v) == 1) {
		g_fastLoadSettings.asyncCollide = v != 0;
		g_fastLoadAsyncSplitSeen = true;
	} else if (!_stricmp(key, "fast_load_async_anims") && sscanf(value, "%d", &v) == 1) {
		g_fastLoadSettings.asyncAnims = v != 0;
		g_fastLoadAsyncSplitSeen = true;
	} else if (!_stricmp(key, "fast_load_background_wait") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.wait = v != 0;
	else if (!_stricmp(key, "fast_load_local_start_wait") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.localReady = v != 0;
	else if (!_stricmp(key, "fast_load_early_view") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.earlyView = v != 0;
	else if (!_stricmp(key, "fast_load_local_transition_wait") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.localTransition = v != 0;
	else if (!_stricmp(key, "fast_load_measure") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.diag = v != 0;
	else if (!_stricmp(key, "fast_load_chat_time") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.chatTime = v != 0;
	else if (!_stricmp(key, "fast_load_less_model_data") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.lessModelData = v != 0;
	else if (!_stricmp(key, "fast_load_less_touch") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.lessTouch = v != 0;
	else if (!_stricmp(key, "fast_load_less_preload") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.lessPreload = v != 0;
	else if (!_stricmp(key, "fast_load_map_packs") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.mapPacks = v != 0;
	else if (!_stricmp(key, "fast_load_file_filter") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.fileFilter = v != 0;
	else if (!_stricmp(key, "fast_load_less_texture_warmup") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.lessTextureWarmup = v != 0;
	else if (!_stricmp(key, "fast_load_wide_directories") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.wideDirectories = v != 0;
	else if (!_stricmp(key, "fast_load_miss_span") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.missSpan = v != 0;
	else if (!_stricmp(key, "fast_load_reuse_graphics") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.reuseGraphics = v != 0;
	else if (!_stricmp(key, "fast_load_keep_index") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.keepIndex = v != 0;
	else if (!_stricmp(key, "fast_load_read_ahead") && sscanf(value, "%d", &v) == 1)
		g_fastLoadSettings.readAhead = v != 0;
}

bool FastLoadLoadSetting(const char* line) {
	const char* eq = strchr(line, '=');
	if (!eq || eq <= line) return false;
	char key[48];
	const size_t n = (size_t)(eq - line);
	if (n >= sizeof(key)) return false;
	memcpy(key, line, n);
	key[n] = 0;
	if (_strnicmp(key, "fast_load_", 10))
		return false;
	FastLoadSettingsLoad(key, eq + 1);
	return true;
}

void FastLoadSaveSettings(FILE* f) {
	fprintf(f, "fast_load_master=%d\nfast_load_repeat_path=%d\nfast_load_vpk_skip=%d\nfast_load_async_mesh=%d\nfast_load_async_collide=%d\nfast_load_async_anims=%d\nfast_load_background_wait=%d\nfast_load_local_start_wait=%d\nfast_load_early_view=%d\nfast_load_local_transition_wait=%d\nfast_load_measure=%d\nfast_load_chat_time=%d\nfast_load_less_model_data=%d\nfast_load_less_touch=%d\nfast_load_less_preload=%d\nfast_load_map_packs=%d\nfast_load_file_filter=%d\nfast_load_less_texture_warmup=%d\nfast_load_wide_directories=%d\nfast_load_miss_span=%d\nfast_load_reuse_graphics=%d\nfast_load_keep_index=%d\nfast_load_read_ahead=%d\n",
		g_fastLoadSettings.enabled ? 1 : 0, g_fastLoadSettings.pathReuse ? 1 : 0, g_fastLoadSettings.vpkSkip ? 1 : 0,
		g_fastLoadSettings.asyncMesh ? 1 : 0, g_fastLoadSettings.asyncCollide ? 1 : 0, g_fastLoadSettings.asyncAnims ? 1 : 0,
		g_fastLoadSettings.wait ? 1 : 0, g_fastLoadSettings.localReady ? 1 : 0, g_fastLoadSettings.earlyView ? 1 : 0, g_fastLoadSettings.localTransition ? 1 : 0, g_fastLoadSettings.diag ? 1 : 0, g_fastLoadSettings.chatTime ? 1 : 0,
		g_fastLoadSettings.lessModelData?1:0,g_fastLoadSettings.lessTouch?1:0,g_fastLoadSettings.lessPreload?1:0,g_fastLoadSettings.mapPacks?1:0,g_fastLoadSettings.fileFilter?1:0,g_fastLoadSettings.lessTextureWarmup?1:0,
		g_fastLoadSettings.wideDirectories?1:0,g_fastLoadSettings.missSpan?1:0,g_fastLoadSettings.reuseGraphics?1:0,
		g_fastLoadSettings.keepIndex?1:0,g_fastLoadSettings.readAhead?1:0);
}

struct FastLoadSettingsReg {
	FastLoadSettingsReg() {
		SkeetoSettingsRegister({ "fast_load", &FastLoadSaveSettings, &FastLoadSettingsLoad, &FastLoadResetSettings });
	}
};
static FastLoadSettingsReg g_fastLoadSettingsReg;
