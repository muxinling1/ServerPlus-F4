#include "settings/skeeto_hud_gate_settings.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

HudSuite g_hudSuite = HudSuite::Off;
int g_orbitMask = kSuiteDefaults;
int g_koiMask = kSuiteDefaults;
int g_deadPrintMask = kSuiteDefaults;
int g_signalMask = kSuiteDefaults;
// The original seven-bit mask has no broadcast preference. Store that
// separately so an existing mask keeps the previously always-on toast.
static constexpr int kAnnouncement = 1 << SigAnnouncement;
static constexpr int kReticle = 1 << SigReticle;
static constexpr int kSelfOnly = 1 << SigSelfOnly;
int g_hudNudgeStep = 1;
bool g_optHudResolutionScale = false;
bool g_optHudSteamAvatars = false;
bool g_optStockHudSteamAvatars = false;

bool HudCustomHidden() {
	return g_optHideAllCustomHud || g_optPauseSampling;
}

void HudGateSettingsResetDefaults() {
	g_hudSuite = HudSuite::Off;
	g_orbitMask = kSuiteDefaults;
	g_koiMask = kSuiteDefaults;
	g_deadPrintMask = kSuiteDefaults;
	g_signalMask = kSuiteDefaults;
	g_hudNudgeStep = 1;
	g_optHudResolutionScale = false;
	g_optHudSteamAvatars = false;
	g_optStockHudSteamAvatars = false;
	g_optHideAllCustomHud = false;
	g_optPauseSampling = false;
	g_hudResolutionScalePct = 100;
	g_hudResolutionScaleRawPct = 100;
}

void HudGateSettingsLoadBegin() {}

static void HudGateSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"hud_signal=%d\nhud_signal_parts=%d\nhud_signal_announcement=%d\nhud_signal_self_only=%d\nhud_signal_crosshair=%d\n"
		"hud_dead_print=%d\nhud_dead_print_parts=%d\nhud_dead_print_self_only=%d\nhud_dead_print_crosshair=%d\n"
		"hud_orbit=%d\nhud_orbit_parts=%d\nhud_orbit_self_only=%d\nhud_orbit_crosshair=%d\n"
		"hud_koi=%d\nhud_koi_parts=%d\nhud_koi_self_only=%d\nhud_koi_crosshair=%d\n"
		"hud_nudge_step=%d\n"
		"hud_resolution_scale=%d\n"
		"hud_steam_avatars=%d\n"
		"hud_stock_steam_avatars=%d\n"
		"hud_hide_all_custom=%d\n"
		"hud_pause_sampling=%d\n",
		g_hudSuite == HudSuite::Signal ? 1 : 0, g_signalMask & kSignalAll & ~kAnnouncement,
		(g_signalMask & kAnnouncement) != 0, (g_signalMask & kSelfOnly) != 0, (g_signalMask & kReticle) != 0,
		g_hudSuite == HudSuite::DeadPrint ? 1 : 0, g_deadPrintMask & kSignalAll, (g_deadPrintMask & kSelfOnly) != 0, (g_deadPrintMask & kReticle) != 0,
		g_hudSuite == HudSuite::Orbit ? 1 : 0, g_orbitMask & kSignalAll, (g_orbitMask & kSelfOnly) != 0, (g_orbitMask & kReticle) != 0,
		g_hudSuite == HudSuite::Koi ? 1 : 0, g_koiMask & kSignalAll, (g_koiMask & kSelfOnly) != 0, (g_koiMask & kReticle) != 0,
		g_hudNudgeStep,
		g_optHudResolutionScale ? 1 : 0,
		g_optHudSteamAvatars ? 1 : 0,
		g_optStockHudSteamAvatars ? 1 : 0,
		g_optHideAllCustomHud ? 1 : 0,
		g_optPauseSampling ? 1 : 0);
}

static void HudGateSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	const auto toggle = [](int& mask, int bit, int enabled) {
		mask = (mask & ~bit) | (enabled ? bit : 0);
	};
	const auto select = [](HudSuite suite, int enabled) {
		if (enabled) g_hudSuite = suite;
		else if (g_hudSuite == suite) g_hudSuite = HudSuite::Off;
	};
	if (!_stricmp(key, "hud_signal") && sscanf(value, "%d", &v) == 1)
		select(HudSuite::Signal,v);
	else if (!_stricmp(key, "hud_dead_print") && sscanf(value, "%d", &v) == 1)
		select(HudSuite::DeadPrint,v);
	else if (!_stricmp(key, "hud_orbit") && sscanf(value, "%d", &v) == 1)
		select(HudSuite::Orbit,v);
	else if (!_stricmp(key, "hud_orbit_self_only") && sscanf(value, "%d", &v) == 1)
		toggle(g_orbitMask,kSelfOnly,v);
	else if (!_stricmp(key, "hud_orbit_crosshair") && sscanf(value, "%d", &v) == 1)
		toggle(g_orbitMask,kReticle,v);
	else if (!_stricmp(key, "hud_orbit_parts") && sscanf(value, "%d", &v) == 1)
		g_orbitMask = (g_orbitMask & ~kSignalAll) | (v & kSignalAll);
	else if (!_stricmp(key, "hud_koi") && sscanf(value, "%d", &v) == 1)
		select(HudSuite::Koi,v);
	else if (!_stricmp(key, "hud_koi_self_only") && sscanf(value, "%d", &v) == 1)
		toggle(g_koiMask,kSelfOnly,v);
	else if (!_stricmp(key, "hud_koi_crosshair") && sscanf(value, "%d", &v) == 1)
		toggle(g_koiMask,kReticle,v);
	else if (!_stricmp(key, "hud_koi_parts") && sscanf(value, "%d", &v) == 1)
		g_koiMask = (g_koiMask & ~kSignalAll) | (v & kSignalAll);
	else if (!_stricmp(key, "hud_dead_print_self_only") && sscanf(value, "%d", &v) == 1)
		toggle(g_deadPrintMask,kSelfOnly,v);
	else if (!_stricmp(key, "hud_dead_print_crosshair") && sscanf(value, "%d", &v) == 1)
		toggle(g_deadPrintMask,kReticle,v);
	else if (!_stricmp(key, "hud_dead_print_parts") && sscanf(value, "%d", &v) == 1)
		g_deadPrintMask = (g_deadPrintMask & ~kSignalAll) | (v & kSignalAll);
	else if (!_stricmp(key, "hud_signal_self_only") && sscanf(value, "%d", &v) == 1)
		toggle(g_signalMask,kSelfOnly,v);
	else if (!_stricmp(key, "hud_signal_crosshair") && sscanf(value, "%d", &v) == 1)
		toggle(g_signalMask,kReticle,v);
	else if (!_stricmp(key, "hud_signal_parts") && sscanf(value, "%d", &v) == 1)
		g_signalMask = (g_signalMask & (kAnnouncement | ~kSignalAll)) | (v & kSignalAll & ~kAnnouncement);
	else if (!_stricmp(key, "hud_signal_announcement") && sscanf(value, "%d", &v) == 1)
		g_signalMask = (g_signalMask & ~kAnnouncement) | (v ? kAnnouncement : 0);
	else if (!_stricmp(key, "hud_nudge_step") && sscanf(value, "%d", &v) == 1)
		g_hudNudgeStep = v < 1 ? 1 : v > kHudNudgeMax ? kHudNudgeMax : v;
	else if (!_stricmp(key, "hud_resolution_scale") && sscanf(value, "%d", &v) == 1)
		g_optHudResolutionScale = v != 0;
	else if (!_stricmp(key, "hud_steam_avatars") && sscanf(value, "%d", &v) == 1)
		g_optHudSteamAvatars = v != 0;
	else if (!_stricmp(key, "hud_stock_steam_avatars") && sscanf(value, "%d", &v) == 1)
		g_optStockHudSteamAvatars = v != 0;
	else if (!_stricmp(key, "hud_hide_all_custom") && sscanf(value, "%d", &v) == 1)
		g_optHideAllCustomHud = v != 0;
	else if (!_stricmp(key, "hud_pause_sampling") && sscanf(value, "%d", &v) == 1)
		g_optPauseSampling = v != 0;
}

struct HudGateSettingsReg {
	HudGateSettingsReg() {
		SkeetoSettingsRegister({ "hud_gate", &HudGateSettingsSave, &HudGateSettingsLoad, &HudGateSettingsResetDefaults });
	}
};
static HudGateSettingsReg g_hudGateSettingsReg;
