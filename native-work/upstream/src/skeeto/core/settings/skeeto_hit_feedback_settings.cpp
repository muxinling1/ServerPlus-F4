#include "settings/skeeto_hit_feedback_settings.h"
#include "clientux/combat/skeeto_hit_feedback_externs.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_settings_registry.h"
#include "clientux/combat/skeeto_style.h"
#include "clientux/combat/skeeto_hit_feedback.h"

#include <cstdio>
#include <cstring>

int g_optHitMode = 0;
bool g_optHitHead = false;
bool g_optFeedbackInterruptSound = false;
bool g_optSiVisual = false;
bool g_optSiSound = false;
bool g_optFeedbackWorkshopRecovery = false;
bool g_optFf = false;
bool g_optSkeetoParticlePlatform = false;
int g_skeetoParticleManifestLimit = kSkeetoParticleManifestDefault;
int g_feedbackStreakWindowSec = 0;
bool g_optBloodSplat = false;

static bool s_hadHitMode = false;
static bool s_hadCiId = false;
static bool s_hadSiId = false;
static int s_legacyCi = -1;
static int s_legacySi = -1;
static bool s_migratedLegacyPtDisp = false;

static int SkeetoParticleManifestLimitNormalize(int v) {
	for (const int limit : kSkeetoParticleManifestLimits)
		if (v == limit) return limit;
	return kSkeetoParticleManifestDefault;
}

static const int kKillStreakWindows[] = { 3, 5, 8, 10, 20, 30, 60, 0 };
static constexpr int kKillStreakWindowCount = sizeof(kKillStreakWindows) / sizeof(kKillStreakWindows[0]);

void HitFeedbackClampStreakWindow() {
	for (int i = 0; i < kKillStreakWindowCount; ++i)
		if (g_feedbackStreakWindowSec == kKillStreakWindows[i]) return;
	g_feedbackStreakWindowSec = 0;
}

static void MigrateLegacyStyleInts(int ciStyle, int siStyle) {
	static const char* kCi[] = { "off", "ci_ow", "ci_apex", "ci_cf", "ci_cod", "ci_l4d2" };
	if (ciStyle >= 0 && ciStyle <= 5)
		DlcSetSelected("ci", kCi[ciStyle]);
	DlcSetSelected("si", siStyle == 0 ? "si_cf" : "si_valorant");
}

void HitFeedbackSettingsResetDefaults() {
	DlcSetStyleLimit(64);
	HitFeedbackBloodSplatReset();
	g_optHitMode = 0;
	g_optFeedbackInterruptSound = false;
	HitFeedbackSetHeadHitEnabled(false);
	g_feedbackStreakWindowSec = 0;
	HitFeedbackResetStyleStreaks();
	g_optSiVisual = false;
	g_optSiSound = false;
	g_optKillFx = false;
	g_optFeedbackWorkshopRecovery = false;
	g_optFf = false;
	g_optSkeetoParticlePlatform = false;
	g_skeetoParticleManifestLimit = kSkeetoParticleManifestDefault;
	DlcSetSelected("ci", "off");
	DlcSetSelected("si", "off");
	DlcSetSelected("ff", "off");
	DlcSetSelected("fx", "off");
	DlcSetSoundSelected("ci", "follow");
	DlcSetSoundSelected("si", "follow");
}

void HitFeedbackSettingsLoadBegin() {
	HitFeedbackSetHeadHitEnabled(false);
	s_hadHitMode = false;
	s_hadCiId = false;
	s_hadSiId = false;
	s_legacyCi = -1;
	s_legacySi = -1;
	s_migratedLegacyPtDisp = false;
	g_optBloodSplat = false;
}

void HitFeedbackSettingsLoadEnd() {
	if ((!s_hadCiId || !s_hadSiId) && (s_legacyCi >= 0 || s_legacySi >= 0))
		MigrateLegacyStyleInts(s_legacyCi >= 0 ? s_legacyCi : 1, s_legacySi >= 0 ? s_legacySi : 1);
}

bool HitFeedbackConsumeLegacyPtDispMigration() {
	const bool migrated = s_migratedLegacyPtDisp;
	s_migratedLegacyPtDisp = false;
	return migrated;
}

static bool HitFeedbackKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_strnicmp(key, "ci_style", 8)) return true;
	if (!_strnicmp(key, "si_style", 8)) return true;
	if (!_strnicmp(key, "ff_", 3)) return true;
	if (!_strnicmp(key, "fx_", 3)) return true;
	if (!_strnicmp(key, "feedback_", 9)) return true;
	if (!_strnicmp(key, "skeeto_particle_", 16)) return true;
	return !_stricmp(key, "hit_mode")
		|| !_stricmp(key, "hit_feedback")
		|| !_stricmp(key, "si_dedicated")
		|| !_stricmp(key, "si_sound")
		|| !_stricmp(key, "kill_fx")
		|| !_stricmp(key, "pt_disp_warm")
		|| !_stricmp(key, "si_streak_window")
		|| !_stricmp(key, "blood_splat")
		|| !_stricmp(key, "ci_kill_voice_id")
		|| !_stricmp(key, "si_kill_voice_id");
}

static void HitFeedbackSaveKillVoiceSelection(FILE* f) {
	fprintf(f, "ci_kill_voice_id=%s\n", DlcGetSoundSelected("ci"));
	fprintf(f, "si_kill_voice_id=%s\n", DlcGetSoundSelected("si"));
}

static void HitFeedbackLoadKillVoiceSelection(const char* key, const char* value) {
	const char* channel = !_stricmp(key, "ci_kill_voice_id") ? "ci"
		: !_stricmp(key, "si_kill_voice_id") ? "si" : nullptr;
	char id[48]{};
	if (channel && sscanf(value, "%47s", id) == 1) DlcSetSoundSelected(channel, id);
}

static void HitFeedbackSettingsSave(FILE* f) {
	if (!f) return;
	const char* ci = DlcGetSelected("ci");
	const char* si = DlcGetSelected("si");
	const char* ff = DlcGetSelected("ff");
	const char* fx = DlcGetSelected("fx");
	fprintf(f,
		"hit_mode=%d\n"
		"ci_style_id=%s\n"
		"si_dedicated=%d\n"
		"si_sound=%d\n"
		"si_style_id=%s\n"
		"ff_feedback=%d\n"
		"ff_style_id=%s\n"
		"kill_fx=%d\n"
		"skeeto_particle_platform=%d\n"
		"skeeto_particle_manifest_limit=%d\n"
		"fx_style_id=%s\n",
		g_optHitMode,
		(ci && ci[0]) ? ci : "off",
		g_optSiVisual ? 1 : 0,
		g_optSiSound ? 1 : 0,
		(si && si[0]) ? si : "off",
		g_optFf ? 1 : 0,
		(ff && ff[0]) ? ff : "off",
		g_optKillFx ? 1 : 0,
		g_optSkeetoParticlePlatform ? 1 : 0,
		g_skeetoParticleManifestLimit,
		(fx && fx[0]) ? fx : "off");
	fprintf(f, "feedback_hit_head=%d\n", g_optHitHead ? 1 : 0);
	fprintf(f, "feedback_interrupt_sound=%d\n", g_optFeedbackInterruptSound ? 1 : 0);
	fprintf(f, "feedback_streak_window=%d\n", g_feedbackStreakWindowSec);
	fprintf(f, "feedback_json_limit=%d\n", DlcStyleLimit());
	fprintf(f, "feedback_workshop_recovery=%d\n", g_optFeedbackWorkshopRecovery ? 1 : 0);
	fprintf(f, "blood_splat=%d\n", g_optBloodSplat ? 1 : 0);
	HitFeedbackSaveKillVoiceSelection(f);
}

static void HitFeedbackSettingsLoad(const char* key, const char* value) {
	if (!HitFeedbackKeyOwned(key) || !value) return;
	int v = 0;
	char id[64]{};
	if (!_stricmp(key, "feedback_json_limit") && sscanf(value, "%d", &v) == 1) {
		DlcSetStyleLimit(v);
	} else if (!_stricmp(key, "feedback_workshop_recovery") && sscanf(value, "%d", &v) == 1) {
		g_optFeedbackWorkshopRecovery = v != 0;
	} else if (!_stricmp(key, "feedback_hit_head") && sscanf(value, "%d", &v) == 1) {
		HitFeedbackSetHeadHitEnabled(v != 0);
	} else if (!_stricmp(key, "feedback_interrupt_sound") && sscanf(value, "%d", &v) == 1) {
		g_optFeedbackInterruptSound = v != 0;
	} else if (!_stricmp(key, "feedback_streak_window") && sscanf(value, "%d", &v) == 1) {
		g_feedbackStreakWindowSec = v;
	} else if (!_stricmp(key, "si_streak_window") && sscanf(value, "%d", &v) == 1) {
		g_feedbackStreakWindowSec = v;
	} else if (!_stricmp(key, "hit_mode") && sscanf(value, "%d", &v) == 1) {
		if (v < 0) v = 0;
		if (v > 2) v = 2;
		g_optHitMode = v;
		s_hadHitMode = true;
	} else if (!s_hadHitMode && !_stricmp(key, "hit_feedback") && sscanf(value, "%d", &v) == 1) {
		g_optHitMode = (v != 0) ? 2 : 0;
	} else if (!_stricmp(key, "ci_style_id") && sscanf(value, "%63s", id) == 1) {
		DlcSetSelected("ci", id);
		s_hadCiId = true;
	} else if (!_stricmp(key, "si_style_id") && sscanf(value, "%63s", id) == 1) {
		DlcSetSelected("si", id);
		s_hadSiId = true;
	} else if (!_stricmp(key, "ff_style_id") && sscanf(value, "%63s", id) == 1) {
		DlcSetSelected("ff", id);
	} else if (!_stricmp(key, "fx_style_id") && sscanf(value, "%63s", id) == 1) {
		DlcSetSelected("fx", id);
	} else if (!_stricmp(key, "ci_style") && sscanf(value, "%d", &v) == 1) {
		s_legacyCi = v;
	} else if (!_stricmp(key, "si_dedicated") && sscanf(value, "%d", &v) == 1) {
		g_optSiVisual = v != 0;
	} else if (!_stricmp(key, "si_sound") && sscanf(value, "%d", &v) == 1) {
		g_optSiSound = v != 0;
	} else if (!_stricmp(key, "si_style") && sscanf(value, "%d", &v) == 1) {
		s_legacySi = (v == 0) ? 0 : 1;
	} else if (!_stricmp(key, "ff_feedback") && sscanf(value, "%d", &v) == 1) {
		g_optFf = v != 0;
	} else if (!_stricmp(key, "kill_fx") && sscanf(value, "%d", &v) == 1) {
		g_optKillFx = v != 0;
	} else if (!_stricmp(key, "skeeto_particle_platform") && sscanf(value, "%d", &v) == 1) {
		g_optSkeetoParticlePlatform = v != 0;
	} else if (!_stricmp(key, "skeeto_particle_manifest_limit") && sscanf(value, "%d", &v) == 1) {
		g_skeetoParticleManifestLimit = SkeetoParticleManifestLimitNormalize(v);
	} else if (!_stricmp(key, "pt_disp_warm") && sscanf(value, "%d", &v) == 1) {
		s_migratedLegacyPtDisp = true;
	} else if (!_stricmp(key, "blood_splat") && sscanf(value, "%d", &v) == 1) {
		g_optBloodSplat = v != 0;
	} else {
		HitFeedbackLoadKillVoiceSelection(key, value);
	}
}

struct HitFeedbackSettingsReg {
	HitFeedbackSettingsReg() {
		SkeetoSettingsRegister({ "hit_feedback", &HitFeedbackSettingsSave, &HitFeedbackSettingsLoad });
	}
};
static HitFeedbackSettingsReg g_hitFeedbackSettingsReg;
