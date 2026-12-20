#include "settings/skeeto_notice_hud_settings.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_settings_registry.h"
#include "clientux/combat/skeeto_throw_notice.h"
#include "hud/world/skeeto_finale_rescue_hud.h"

#include <cstdio>
#include <cstring>

static bool NoticeHudKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_strnicmp(key, "tank_rock_notice", 16)) return true;
	if (!_strnicmp(key, "tankrocknoticehud_", 18)) return true;
	if (!_strnicmp(key, "throw_notice_hud", 16)) return true;
	if (!_strnicmp(key, "si_warning_hud_", 15)) return true;
	if (!_strnicmp(key, "client_si_", 10)) return true;
	if (!_stricmp(key, "finale_rescue_hud")) return true;
	if (!_stricmp(key, "client_finale_rescue_hud")) return true;
	if (!_stricmp(key, "client_finale_rescue_seconds")) return true;
	if (!_stricmp(key, "feedback_throw_voice")) return true;
	return !_stricmp(key, "custom_director_hud");
}

void NoticeHudSettingsResetDefaults() {
	g_optThrowNoticeHud = false;
	g_optCfThrowVoice = false;
	ThrowNoticeHudClear();
	ThrowNoticeHudResetProjectiles();
	g_optClientSiSpawnHud = false;
	g_optClientSiProximityHud = false;
	g_siWarnStyle = 0;
	g_siWarnAbs = false;
	g_siWarnAlign = 4;
	g_siWarnOffX = 0;
	g_siWarnOffY = 72;
	g_siWarnScale = 100;
	g_optFinaleRescueHud = false;
	g_optTankRockNotice = false;
	g_tankRockNoticeMs = 2200;
	FinaleHudResetPos();
	TankRockNoticeHudResetPos();
	g_tankRockNoticeHudFont = 18;
	g_tankRockNoticeHudScale = 100;
	TankRockNoticeClear();
	TankRockNoticeHudInvalidateFont();
	FinaleRescueHudClear();
	g_optCustomDirectorHud = false;
}

void NoticeHudSettingsLoadBegin() {}

static bool NoticeHudLoadSetting(const char* line) {
	if (!line) return false;
	int v = 0;
	if (sscanf(line, "client_finale_rescue_hud=%d", &v) == 1) {
		g_optFinaleRescueHud = v != 0;
		return true;
	}
	if (sscanf(line, "client_finale_rescue_seconds=%d", &v) == 1) return true;
	if (sscanf(line, "finale_rescue_hud=%d", &v) == 1) {
		g_optFinaleRescueHud = v != 0;
		return true;
	}
	if (sscanf(line, "tank_rock_notice=%d", &v) == 1) {
		g_optTankRockNotice = v != 0;
		if (!g_optTankRockNotice) NoticeHudOnTankRockDisabled();
		return true;
	}
	if (sscanf(line, "tank_rock_notice_ms=%d", &v) == 1) {
		g_tankRockNoticeMs = v;
		NoticeHudClampTankRockNoticeMs();
		return true;
	}
	if (sscanf(line, "tankrocknoticehud_abs=%d", &v) == 1) { g_tankRockNoticeHudAbs = v != 0; return true; }
	if (sscanf(line, "tankrocknoticehud_align=%d", &v) == 1) { g_tankRockNoticeHudAlign = v; return true; }
	if (sscanf(line, "tankrocknoticehud_offset_x=%d", &v) == 1) { g_tankRockNoticeHudOffX = v; return true; }
	if (sscanf(line, "tankrocknoticehud_offset_y=%d", &v) == 1) { g_tankRockNoticeHudOffY = v; return true; }
	if (sscanf(line, "tankrocknoticehud_font=%d", &v) == 1) { g_tankRockNoticeHudFont = v; return true; }
	if (sscanf(line, "tankrocknoticehud_scale=%d", &v) == 1) { g_tankRockNoticeHudScale = v; return true; }
	if (sscanf(line, "throw_notice_hud=%d", &v) == 1) {
		g_optThrowNoticeHud = v != 0;
		return true;
	}
	if (sscanf(line, "feedback_throw_voice=%d", &v) == 1) {
		g_optCfThrowVoice = v != 0;
		return true;
	}
	if (sscanf(line, "throw_notice_hud_abs=%d", &v) == 1) { g_throwNoticeHudAbs = v != 0; return true; }
	if (sscanf(line, "throw_notice_hud_align=%d", &v) == 1) { g_throwNoticeHudAlign = v; return true; }
	if (sscanf(line, "throw_notice_hud_offset_x=%d", &v) == 1) { g_throwNoticeHudOffX = v; return true; }
	if (sscanf(line, "throw_notice_hud_offset_y=%d", &v) == 1) { g_throwNoticeHudOffY = v; return true; }
	if (sscanf(line, "client_si_spawn_hud=%d", &v) == 1) { g_optClientSiSpawnHud = v != 0; return true; }
	if (sscanf(line, "client_si_proximity_hud=%d", &v) == 1) { g_optClientSiProximityHud = v != 0; return true; }
	if (sscanf(line, "si_warning_hud_style=%d", &v) == 1) { g_siWarnStyle = v; return true; }
	if (sscanf(line, "si_warning_hud_abs=%d", &v) == 1) { g_siWarnAbs = v != 0; return true; }
	if (sscanf(line, "si_warning_hud_align=%d", &v) == 1) { g_siWarnAlign = v; return true; }
	if (sscanf(line, "si_warning_hud_off_x=%d", &v) == 1) { g_siWarnOffX = v; return true; }
	if (sscanf(line, "si_warning_hud_off_y=%d", &v) == 1) { g_siWarnOffY = v; return true; }
	if (sscanf(line, "si_warning_hud_scale=%d", &v) == 1) { g_siWarnScale = v; return true; }
	if (sscanf(line, "custom_director_hud=%d", &v) == 1) {
		g_optCustomDirectorHud = v != 0;
		return true;
	}
	return false;
}

static void NoticeHudSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "finale_rescue_hud=%d\n", g_optFinaleRescueHud ? 1 : 0);
	fprintf(f,
		"tank_rock_notice=%d\n"
		"tank_rock_notice_ms=%d\n"
		"tankrocknoticehud_abs=%d\n"
		"tankrocknoticehud_align=%d\n"
		"tankrocknoticehud_offset_x=%d\n"
		"tankrocknoticehud_offset_y=%d\n"
		"tankrocknoticehud_font=%d\n"
		"tankrocknoticehud_scale=%d\n"
		"throw_notice_hud=%d\n"
		"throw_notice_hud_abs=%d\n"
		"throw_notice_hud_align=%d\n"
		"throw_notice_hud_offset_x=%d\n"
		"throw_notice_hud_offset_y=%d\n"
		"custom_director_hud=%d\n",
		g_optTankRockNotice ? 1 : 0,
		g_tankRockNoticeMs,
		g_tankRockNoticeHudAbs ? 1 : 0,
		g_tankRockNoticeHudAlign,
		g_tankRockNoticeHudOffX,
		g_tankRockNoticeHudOffY,
		g_tankRockNoticeHudFont,
		g_tankRockNoticeHudScale,
		g_optThrowNoticeHud ? 1 : 0,
		g_throwNoticeHudAbs ? 1 : 0,
		g_throwNoticeHudAlign,
		g_throwNoticeHudOffX,
		g_throwNoticeHudOffY,
		g_optCustomDirectorHud ? 1 : 0);
	fprintf(f, "feedback_throw_voice=%d\n", g_optCfThrowVoice ? 1 : 0);
	fprintf(f, "client_si_spawn_hud=%d\n", g_optClientSiSpawnHud ? 1 : 0);
	fprintf(f, "client_si_proximity_hud=%d\n", g_optClientSiProximityHud ? 1 : 0);
	fprintf(f, "si_warning_hud_style=%d\n", g_siWarnStyle);
	fprintf(f, "si_warning_hud_abs=%d\nsi_warning_hud_align=%d\n", g_siWarnAbs ? 1 : 0, g_siWarnAlign);
	fprintf(f, "si_warning_hud_off_x=%d\nsi_warning_hud_off_y=%d\nsi_warning_hud_scale=%d\n",
		g_siWarnOffX, g_siWarnOffY, g_siWarnScale);
}

static void NoticeHudSettingsLoad(const char* key, const char* value) {
	if (!NoticeHudKeyOwned(key) || !value) return;
	char line[128];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	NoticeHudLoadSetting(line);
}

struct NoticeHudSettingsReg {
	NoticeHudSettingsReg() {
		SkeetoSettingsRegister({ "notice_hud", &NoticeHudSettingsSave, &NoticeHudSettingsLoad });
	}
};
static NoticeHudSettingsReg g_noticeHudSettingsReg;