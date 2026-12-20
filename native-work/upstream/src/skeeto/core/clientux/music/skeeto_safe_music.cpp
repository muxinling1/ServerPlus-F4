#include "clientux/music/skeeto_safe_music.h"
#include "settings/skeeto_settings_save_schedule.h"

#include "platform/skeeto_background.h"
#include "bus/skeeto_proxy_bridge.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

static bool g_optSafeMusic = false, g_safeMusicRandom = false;
static int g_safeMusicVolume = 100, g_safeMusicVolumeStep = 5;
static char g_safeMusicSelected[256]{};
static SkeetoSafeMusicCatalog g_safeMusicCatalog{};
static std::atomic_bool g_safeMusicHookWanted{false}, g_safeMusicChapterClaimed{false};
static std::atomic_bool g_safeMusicRequestBusy{false};
static std::atomic_uint g_safeMusicChapterEpoch{1};
static std::atomic_bool g_safeMusicEventPending{false};
static bool g_safeMusicPreviewPending = false;
static bool g_safeMusicConfigDirty = true;

SafeMusicMenuState SafeMusicOptions() {
	return {g_optSafeMusic, g_safeMusicRandom, g_safeMusicVolume, g_safeMusicVolumeStep};
}

const SkeetoSafeMusicCatalog& SafeMusicCatalog() { return g_safeMusicCatalog; }
int SafeMusicCatalogEntryCount() { return g_safeMusicCatalog.count; }
const char* SafeMusicSelectedTrack() { return g_safeMusicSelected; }
int* SafeMusicVolumePtr() { return &g_safeMusicVolume; }

void SafeMusicSelectTrack(int index) {
	strcpy_s(g_safeMusicSelected, g_safeMusicCatalog.names[index]);
	g_safeMusicConfigDirty = true;
}

void SafeMusicLeaveMenu() {
	g_safeMusicPreviewPending = false;
	if (!g_optSafeMusic) SkeetoSafeMusicCancel();
}

void SafeMusicApplyMenuAction(SafeMusicMenuAction action) {
	switch (action) {
	case SafeMusicMenuAction::ToggleEnabled:
		g_optSafeMusic = !g_optSafeMusic;
		if (!g_optSafeMusic) {
			g_safeMusicHookWanted.store(false, std::memory_order_release);
			SafeMusicResetChapter();
		}
		break;
	case SafeMusicMenuAction::ToggleRandom: g_safeMusicRandom = !g_safeMusicRandom; break;
	case SafeMusicMenuAction::OpenTrackList: break;
	case SafeMusicMenuAction::AdjustVolume: SafeMusicAdjustVolume(0); break;
	case SafeMusicMenuAction::CycleVolumeStep: {
		const int steps[] = {1, 5, 10, 20};
		int index = 0;
		for (int i = 0; i < 4; ++i) if (steps[i] == g_safeMusicVolumeStep) index = i;
		g_safeMusicVolumeStep = steps[(index + 1) % 4];
		break;
	}
	case SafeMusicMenuAction::RescanTracks: SkeetoSafeMusicReload(); break;
	case SafeMusicMenuAction::Preview: SkeetoSafeMusicCancel(); g_safeMusicPreviewPending = true; break;
	case SafeMusicMenuAction::Stop: g_safeMusicPreviewPending = false; SkeetoSafeMusicCancel(); break;
	}
	g_safeMusicConfigDirty = true;
}

void SafeMusicResetSettings() {
	g_optSafeMusic = false;
	g_safeMusicRandom = false;
	g_safeMusicVolume = 100;
	g_safeMusicVolumeStep = 5;
	g_safeMusicSelected[0] = 0;
}

bool SafeMusicLoadSetting(const char* line) {
	int v = 0;
	if (sscanf(line, "safe_music_enabled=%d", &v) == 1) { g_optSafeMusic = v != 0; return true; }
	if (sscanf(line, "safe_music_random=%d", &v) == 1) { g_safeMusicRandom = v != 0; return true; }
	if (sscanf(line, "safe_music_volume=%d", &v) == 1) { g_safeMusicVolume = v < 0 ? 0 : v > 100 ? 100 : v; return true; }
	if (sscanf(line, "safe_music_volume_step=%d", &v) == 1) {
		g_safeMusicVolumeStep = (v == 1 || v == 5 || v == 10 || v == 20) ? v : 5;
		return true;
	}
	if (!strncmp(line, "safe_music_selected=", 20)) {
		strncpy_s(g_safeMusicSelected, line + 20, _TRUNCATE);
		g_safeMusicSelected[strcspn(g_safeMusicSelected, "\r\n")] = 0;
		if (strpbrk(g_safeMusicSelected, "/\\")) g_safeMusicSelected[0] = 0;
		return true;
	}
	return false;
}

void SafeMusicSaveSettings(FILE* f) {
	fprintf(f, "safe_music_enabled=%d\nsafe_music_random=%d\nsafe_music_volume=%d\n"
		"safe_music_volume_step=%d\nsafe_music_selected=%s\n",
		g_optSafeMusic ? 1 : 0, g_safeMusicRandom ? 1 : 0, g_safeMusicVolume,
		g_safeMusicVolumeStep, g_safeMusicSelected);
}

static void SafeMusicSettingsLoad(const char* key, const char* value) {
	if (!key || !key[0] || !value) return;
	if (strncmp(key, "safe_music_", 11) != 0) return;
	char line[512];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	SafeMusicLoadSetting(line);
}

struct SafeMusicSettingsReg {
	SafeMusicSettingsReg() {
		SkeetoSettingsRegister({ "safe_music", &SafeMusicSaveSettings, &SafeMusicSettingsLoad, &SafeMusicResetSettings });
	}
};
static SafeMusicSettingsReg g_safeMusicSettingsReg;

static bool SafeMusicSampleMatches(const char* sample) {
	if (!sample) return false;
	int prefix = 0;
	while (*sample && strchr("@#*^)$!?", *sample) && prefix++ < 16) ++sample;
	char normalized[128]{};
	int length = 0;
	for (; length < (int)sizeof(normalized) - 1 && sample[length]; ++length)
		normalized[length] = sample[length] == '\\' ? '/' : sample[length];
	if (sample[length]) return false;
	return !_stricmp(normalized, "music/safe/themonsterswithout.wav")
		|| !_stricmp(normalized, "music/safe/themonsterswithout_l4d1.wav");
}

static bool SafeMusicRequestChapter() {
	if (!g_safeMusicHookWanted.load(std::memory_order_acquire)) return false;
	if (g_safeMusicChapterClaimed.load(std::memory_order_acquire)) return true;
	if (g_safeMusicRequestBusy.exchange(true, std::memory_order_acq_rel)) return false;
	const unsigned epoch = g_safeMusicChapterEpoch.load(std::memory_order_acquire);
	const bool queued = SkeetoSafeMusicQueuePlay();
	const bool success = queued && epoch == g_safeMusicChapterEpoch.load(std::memory_order_acquire)
		&& g_safeMusicHookWanted.load(std::memory_order_acquire);
	if (success) g_safeMusicChapterClaimed.store(true, std::memory_order_release);
	if (epoch != g_safeMusicChapterEpoch.load(std::memory_order_acquire))
		g_safeMusicChapterClaimed.store(false, std::memory_order_release);
	g_safeMusicRequestBusy.store(false, std::memory_order_release);
	return success;
}

void SafeMusicResetChapter() {
	g_safeMusicChapterEpoch.fetch_add(1, std::memory_order_acq_rel);
	g_safeMusicChapterClaimed.store(false, std::memory_order_release);
	g_safeMusicEventPending.store(false, std::memory_order_release);
	SkeetoSafeMusicCancel();
}

void SafeMusicPaintPump(bool menu, const char* gameDirectory, const std::atomic_bool& connected,
	const std::atomic_bool& soundHookInstalled) {
	const bool feature = g_optSafeMusic && SkeetoFeaturesOn();
	static bool lastMenu = false, lastFeature = false;
	// Once disabled configuration is applied, leave the module at a flags-only gate.
	if (!feature && !menu && !lastMenu && !lastFeature && !g_safeMusicConfigDirty) return;
	static DWORD modeAt = 0;
	static bool scavenge = true;
	const DWORD now = GetTickCount();
	if (feature && (!modeAt || (LONG)(now - modeAt) >= 0)) {
		modeAt = now + 1000;
		const char* mode = ReadMpGamemode();
		scavenge = !mode || strstr(mode, "scavenge") != nullptr;
	}
	const bool hookWanted = feature && !scavenge && connected.load(std::memory_order_acquire);
	const bool wasWanted = g_safeMusicHookWanted.exchange(hookWanted, std::memory_order_acq_rel);
	if (wasWanted && !hookWanted) SafeMusicResetChapter();
	static DWORD configureAt = 0;
	if (g_safeMusicConfigDirty || lastMenu != menu || lastFeature != feature
		|| !configureAt || (LONG)(now - configureAt) >= 0) {
		g_safeMusicConfigDirty = false;
		lastMenu = menu; lastFeature = feature;
		configureAt = now + 100;
		SkeetoSafeMusicConfigure(gameDirectory, feature || menu, g_safeMusicVolume,
			g_safeMusicRandom, g_safeMusicSelected);
	}
	SkeetoSafeMusicResourcePump(!g_paintLoading.load(std::memory_order_relaxed));
	if (menu && SkeetoSafeMusicGetCatalog(&g_safeMusicCatalog)) MenuMarkDirty();
	// Event is only a fallback: do not replace stock music when the existing ABI hook failed.
	if (g_safeMusicEventPending.exchange(false, std::memory_order_acq_rel)
		&& soundHookInstalled.load(std::memory_order_acquire)) SafeMusicRequestChapter();
	if (g_safeMusicPreviewPending) {
		if (!menu) g_safeMusicPreviewPending = false;
		else if (SkeetoSafeMusicQueuePlay()) g_safeMusicPreviewPending = false;
	}
}

void SafeMusicAdjustVolume(int delta) {
	g_safeMusicVolume = ClampAdd(g_safeMusicVolume, delta, 0, 100);
	AudioMixerPushConVars();
	RequestDeferredSettingsSave(GetTickCount() + 400);
	MenuMarkDirty();
}

bool SafeMusicHookWanted() {
	return g_safeMusicHookWanted.load(std::memory_order_acquire);
}

bool SafeMusicReplaceStockSample(const char* sample) {
	return SafeMusicHookWanted() && SafeMusicSampleMatches(sample) && SafeMusicRequestChapter();
}

void SafeMusicRequestTransition() {
	if (SafeMusicHookWanted())
		g_safeMusicEventPending.store(true, std::memory_order_release);
}
