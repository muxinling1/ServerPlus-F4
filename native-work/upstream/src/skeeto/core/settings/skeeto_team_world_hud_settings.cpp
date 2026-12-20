#include "settings/skeeto_team_world_hud_settings.h"
#include "hud/shared/skeeto_interaction_skin.h"
#include "hud/satellite/skeeto_hud.h"
#include "hud/world/skeeto_tank_rock_path.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_proxy_bridge.h"
#include "settings/skeeto_settings_registry.h"

extern bool g_optTeamWorldNames;
extern bool g_optNativeWorldNames;
extern int g_dirHudLayoutFont;

#include <cstdio>
#include <cstring>

static bool g_teamWorldHadDirLayoutFont = false;

static bool TeamWorldHudKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_strnicmp(key, "teamhud", 7)) return true;
	if (!_strnicmp(key, "team_world_", 11)) return true;
	if (!_strnicmp(key, "selfhud_", 8)) return true;
	if (!_strnicmp(key, "dirhud_", 7)) return true;
	if (!_strnicmp(key, "witch_startle_hud", 17)) return true;
	if (!_strnicmp(key, "bwself_hud", 10)) return true;
	if (!_stricmp(key, "dirhud_abs")) return true;
	if (!_stricmp(key, "native_world_names")) return true;
	if (!_strnicmp(key, "world_", 6)) {
		if (!_stricmp(key, "world_hud_hide_all")) return true;
		if (!_stricmp(key, "world_witch_hp")) return true;
		static const char* kWorldNoticeKeys[] = {
			"world_ff_notice", "world_witch_notice", "world_tank_notice", "world_rescue_notice",
			"world_melee_skeet_notice", "world_level_notice", "world_skeet_notice",
			"world_tongue_cut_notice", "world_melee_crown_notice", "world_crown_notice",
			"world_action_progress", "world_action_progress_style", "world_bile_mark", "world_tank_slayer_notice",
			"world_witch_startle", "world_black_white", "world_notice_texture_styles",
			"world_rock_skeet_notice", "world_rock_skeet_texture", "world_extra_notice_texture_styles",
		};
		for (const char* owned : kWorldNoticeKeys) {
			if (!_stricmp(key, owned)) return true;
		}
	}
	return false;
}

void TeamWorldHudSettingsLoadBegin() {
	g_teamWorldHadDirLayoutFont = false;
}

void TeamWorldHudSettingsLoadEnd() {
	if (!g_teamWorldHadDirLayoutFont) g_dirHudLayoutFont = g_dirHudFont;
}

bool TeamWorldHudLoadSetting(const char* line) {
	if (!line) return false;
	int v = 0;
	if (sscanf(line, "teamhud=%d", &v) == 1) { g_optTeamHud = v != 0; return true; }
	if (sscanf(line, "team_world_names_size=%d", &v) == 1) {
		g_teamWorldNamesSize = (v >= 12 && v <= 22) ? ((v + 1) & ~1) : 14;
		return true;
	}
	if (sscanf(line, "team_world_names_color=%d", &v) == 1) {
		g_teamWorldNamesColor = (v >= 0 && v <= 0xFFFFFF) ? v : RGB(210, 235, 255);
		return true;
	}
	if (sscanf(line, "team_world_names=%d", &v) == 1) { g_optTeamWorldNames = v != 0; return true; }
	if (sscanf(line, "team_world_hud=%d", &v) == 1) { g_optTeamWorldHud = v != 0; return true; }
	if (sscanf(line, "world_notice_texture_styles=%d", &v) == 1) {
		if (v >= 0 && static_cast<unsigned>(v) <= kWorldNoticeOriginalStyleMask)
			g_worldNoticeTextureStyles = (g_worldNoticeTextureStyles & ~kWorldNoticeOriginalStyleMask) | static_cast<unsigned>(v);
		return true;
	}
	if (sscanf(line, "world_rock_skeet_texture=%d", &v) == 1) {
		g_worldNoticeTextureStyles = (g_worldNoticeTextureStyles & ~kWorldNoticeRockSkeetTexture)
			| (v ? kWorldNoticeRockSkeetTexture : 0u);
		return true;
	}
	if (sscanf(line, "world_extra_notice_texture_styles=%d", &v) == 1) {
		if (v >= 0 && static_cast<unsigned>(v) <= (kWorldNoticeNewStyleMask >> kWorldNoticeNewStyleStart))
			g_worldNoticeTextureStyles = (g_worldNoticeTextureStyles & ~kWorldNoticeNewStyleMask)
				| (static_cast<unsigned>(v) << kWorldNoticeNewStyleStart);
		return true;
	}
	if (sscanf(line, "world_rock_skeet_notice=%d", &v) == 1) {
		g_optWorldRockSkeet = v != 0;
		if (!g_optWorldRockSkeet) WorldNoticeClearRockSkeet();
		return true;
	}
	if (sscanf(line, "world_ff_notice=%d", &v) == 1) { g_optWorldFriendlyFire = v != 0; return true; }
	if (sscanf(line, "world_witch_notice=%d", &v) == 1) { g_optWorldWitchKill = v != 0; return true; }
	if (sscanf(line, "world_tank_notice=%d", &v) == 1) { g_optWorldTankKill = v != 0; return true; }
	if (sscanf(line, "world_rescue_notice=%d", &v) == 1) { g_optWorldRescue = v != 0; return true; }
	if (sscanf(line, "world_melee_skeet_notice=%d", &v) == 1) { g_optWorldMeleeSkeet = v != 0; return true; }
	if (sscanf(line, "world_level_notice=%d", &v) == 1) { g_optWorldLevel = v != 0; return true; }
	if (sscanf(line, "world_skeet_notice=%d", &v) == 1) { g_optWorldSkeet = v != 0; return true; }
	if (sscanf(line, "world_tongue_cut_notice=%d", &v) == 1) { g_optWorldTongueCut = v != 0; return true; }
	if (sscanf(line, "world_melee_crown_notice=%d", &v) == 1) { g_optWorldMeleeCrown = v != 0; return true; }
	if (sscanf(line, "world_crown_notice=%d", &v) == 1) { g_optWorldCrown = v != 0; return true; }
	if (sscanf(line, "world_action_progress=%d", &v) == 1) { g_optWorldActionProgress = v != 0; return true; }
	if (sscanf(line, "world_action_progress_style=%d", &v) == 1) { g_worldInteractionStyle = interaction_hud::NormalizeStyle(v); return true; }
	if (sscanf(line, "world_black_white=%d", &v) == 1) { g_optWorldBlackWhite = v != 0; return true; }
	if (sscanf(line, "world_witch_hp=%d", &v) == 1) return true; // removed 2026-09-16
	if (sscanf(line, "world_bile_mark=%d", &v) == 1) { g_optWorldBileMark = v != 0; return true; }
	if (sscanf(line, "world_tank_slayer_notice=%d", &v) == 1) { g_optWorldTankSlayer = v != 0; return true; }
	if (sscanf(line, "world_witch_startle=%d", &v) == 1) { g_optWorldWitchStartle = v != 0; return true; }
	if (sscanf(line, "world_hud_hide_all=%d", &v) == 1) { g_optHideAllWorldHud = v != 0; return true; }
	if (sscanf(line, "teamhud_font=%d", &v) == 1) { g_teamHudFont = v; return true; }
	if (sscanf(line, "teamhud_sel=%d", &v) == 1) { g_teamHudSel = v; return true; }
	if (sscanf(line, "teamhud_style=%d", &v) == 1) { g_teamHudStyle = v; return true; }
	if (sscanf(line, "teamhud_scale=%d", &v) == 1) { g_teamHudScale = v; return true; }
	if (sscanf(line, "teamhud_show=%d", &v) == 1) { g_teamHudShow = v; return true; }
	if (sscanf(line, "teamhud_max_others=%d", &v) == 1) { g_teamHudMaxOthers = v; return true; }
	if (sscanf(line, "teamhud_x=%d,%d,%d,%d,%d,%d,%d,%d",
		&g_teamHudX[0], &g_teamHudX[1], &g_teamHudX[2], &g_teamHudX[3],
		&g_teamHudX[4], &g_teamHudX[5], &g_teamHudX[6], &g_teamHudX[7]) == 8)
		return true;
	if (sscanf(line, "teamhud_y=%d,%d,%d,%d,%d,%d,%d,%d",
		&g_teamHudY[0], &g_teamHudY[1], &g_teamHudY[2], &g_teamHudY[3],
		&g_teamHudY[4], &g_teamHudY[5], &g_teamHudY[6], &g_teamHudY[7]) == 8)
		return true;
	if (sscanf(line, "native_world_names=%d", &v) == 1) { g_optNativeWorldNames = v != 0; return true; }
	if (sscanf(line, "selfhud_x=%d", &v) == 1) { g_selfHudX = v; return true; }
	if (sscanf(line, "selfhud_y=%d", &v) == 1) { g_selfHudY = v; return true; }
	if (sscanf(line, "dirhud_abs=%d", &v) == 1) { g_dirHudAbs = v != 0; return true; }
	if (sscanf(line, "dirhud_x=%d", &v) == 1) { g_dirHudX = v; return true; }
	if (sscanf(line, "dirhud_y=%d", &v) == 1) { g_dirHudY = v; return true; }
	if (sscanf(line, "dirhud_scale=%d", &v) == 1) { g_dirHudScale = v; return true; }
	if (sscanf(line, "dirhud_font=%d", &v) == 1) { g_dirHudFont = v; return true; }
	if (sscanf(line, "dirhud_layout_font=%d", &v) == 1) {
		g_dirHudLayoutFont = v;
		g_teamWorldHadDirLayoutFont = true;
		return true;
	}
	if (sscanf(line, "witch_startle_hud=%d", &v) == 1) { g_optWitchStartleHud = v != 0; return true; }
	if (sscanf(line, "witch_startle_hud_abs=%d", &v) == 1) { g_witchStartleHudAbs = v != 0; return true; }
	if (sscanf(line, "witch_startle_hud_align=%d", &v) == 1) { g_witchStartleHudAlign = v; return true; }
	if (sscanf(line, "witch_startle_hud_offset_x=%d", &v) == 1) { g_witchStartleHudOffX = v; return true; }
	if (sscanf(line, "witch_startle_hud_offset_y=%d", &v) == 1) { g_witchStartleHudOffY = v; return true; }
	if (sscanf(line, "witch_startle_hud_font=%d", &v) == 1) { g_witchStartleHudFont = v; return true; }
	if (sscanf(line, "witch_startle_hud_scale=%d", &v) == 1) { g_witchStartleHudScale = v; return true; }
	if (sscanf(line, "bwself_hud=%d", &v) == 1) { g_optBwSelfHud = v != 0; return true; }
	if (sscanf(line, "bwself_hud_abs=%d", &v) == 1) { g_bwSelfHudAbs = v != 0; return true; }
	if (sscanf(line, "bwself_hud_align=%d", &v) == 1) { g_bwSelfHudAlign = v; return true; }
	if (sscanf(line, "bwself_hud_offset_x=%d", &v) == 1) { g_bwSelfHudOffX = v; return true; }
	if (sscanf(line, "bwself_hud_offset_y=%d", &v) == 1) { g_bwSelfHudOffY = v; return true; }
	if (sscanf(line, "bwself_hud_scale=%d", &v) == 1) { g_bwSelfHudScale = v; return true; }
	return false;
}

static void TeamWorldHudSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"teamhud=%d\n"
		"team_world_names_size=%d\n"
		"team_world_names_color=%d\n"
		"team_world_names=%d\n"
		"team_world_hud=%d\n"
		"world_notice_texture_styles=%u\n"
		"world_rock_skeet_notice=%d\n"
		"world_rock_skeet_texture=%d\n"
		"world_extra_notice_texture_styles=%u\n"
		"world_ff_notice=%d\n"
		"world_witch_notice=%d\n"
		"world_tank_notice=%d\n"
		"world_rescue_notice=%d\n"
		"world_melee_skeet_notice=%d\n"
		"world_level_notice=%d\n"
		"world_skeet_notice=%d\n"
		"world_tongue_cut_notice=%d\n"
		"world_melee_crown_notice=%d\n"
		"world_crown_notice=%d\n"
		"world_action_progress=%d\n"
		"world_action_progress_style=%d\n"
		"world_bile_mark=%d\n"
		"world_tank_slayer_notice=%d\n"
		"world_witch_startle=%d\n"
		"world_black_white=%d\n"
		"teamhud_font=%d\n"
		"teamhud_sel=%d\n"
		"teamhud_style=%d\n"
		"teamhud_scale=%d\n"
		"teamhud_show=%d\n"
		"teamhud_max_others=%d\n"
		"teamhud_x=%d,%d,%d,%d,%d,%d,%d,%d\n"
		"teamhud_y=%d,%d,%d,%d,%d,%d,%d,%d\n"
		"world_hud_hide_all=%d\n",
		g_optTeamHud ? 1 : 0,
		g_teamWorldNamesSize,
		g_teamWorldNamesColor,
		g_optTeamWorldNames ? 1 : 0,
		g_optTeamWorldHud ? 1 : 0,
		g_worldNoticeTextureStyles & kWorldNoticeOriginalStyleMask,
		g_optWorldRockSkeet ? 1 : 0,
		(g_worldNoticeTextureStyles & kWorldNoticeRockSkeetTexture) ? 1 : 0,
		(g_worldNoticeTextureStyles & kWorldNoticeNewStyleMask) >> kWorldNoticeNewStyleStart,
		g_optWorldFriendlyFire ? 1 : 0,
		g_optWorldWitchKill ? 1 : 0,
		g_optWorldTankKill ? 1 : 0,
		g_optWorldRescue ? 1 : 0,
		g_optWorldMeleeSkeet ? 1 : 0,
		g_optWorldLevel ? 1 : 0,
		g_optWorldSkeet ? 1 : 0,
		g_optWorldTongueCut ? 1 : 0,
		g_optWorldMeleeCrown ? 1 : 0,
		g_optWorldCrown ? 1 : 0,
		g_optWorldActionProgress ? 1 : 0,
		g_worldInteractionStyle,
		g_optWorldBileMark ? 1 : 0,
		g_optWorldTankSlayer ? 1 : 0,
		g_optWorldWitchStartle ? 1 : 0,
		g_optWorldBlackWhite ? 1 : 0,
		g_teamHudFont,
		g_teamHudSel,
		g_teamHudStyle,
		g_teamHudScale,
		g_teamHudShow,
		g_teamHudMaxOthers,
		g_teamHudX[0], g_teamHudX[1], g_teamHudX[2], g_teamHudX[3],
		g_teamHudX[4], g_teamHudX[5], g_teamHudX[6], g_teamHudX[7],
		g_teamHudY[0], g_teamHudY[1], g_teamHudY[2], g_teamHudY[3],
		g_teamHudY[4], g_teamHudY[5], g_teamHudY[6], g_teamHudY[7],
		g_optHideAllWorldHud ? 1 : 0);
	fprintf(f,
		"native_world_names=%d\n"
		"selfhud_x=%d\n"
		"selfhud_y=%d\n"
		"dirhud_abs=%d\n"
		"dirhud_x=%d\n"
		"dirhud_y=%d\n"
		"dirhud_scale=%d\n"
		"dirhud_font=%d\n"
		"dirhud_layout_font=%d\n",
		g_optNativeWorldNames ? 1 : 0,
		g_selfHudX,
		g_selfHudY,
		g_dirHudAbs ? 1 : 0,
		g_dirHudX,
		g_dirHudY,
		g_dirHudScale,
		g_dirHudFont,
		g_dirHudLayoutFont);
	fprintf(f,
		"witch_startle_hud=%d\n"
		"witch_startle_hud_abs=%d\n"
		"witch_startle_hud_align=%d\n"
		"witch_startle_hud_offset_x=%d\n"
		"witch_startle_hud_offset_y=%d\n"
		"witch_startle_hud_font=%d\n"
		"witch_startle_hud_scale=%d\n"
		"bwself_hud=%d\n"
		"bwself_hud_abs=%d\n"
		"bwself_hud_align=%d\n"
		"bwself_hud_offset_x=%d\n"
		"bwself_hud_offset_y=%d\n"
		"bwself_hud_scale=%d\n",
		g_optWitchStartleHud ? 1 : 0,
		g_witchStartleHudAbs ? 1 : 0,
		g_witchStartleHudAlign,
		g_witchStartleHudOffX,
		g_witchStartleHudOffY,
		g_witchStartleHudFont,
		g_witchStartleHudScale,
		g_optBwSelfHud ? 1 : 0,
		g_bwSelfHudAbs ? 1 : 0,
		g_bwSelfHudAlign,
		g_bwSelfHudOffX,
		g_bwSelfHudOffY,
		g_bwSelfHudScale);
}

static void TeamWorldHudSettingsLoad(const char* key, const char* value) {
	if (!TeamWorldHudKeyOwned(key) || !value) return;
	char line[256];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	TeamWorldHudLoadSetting(line);
}

void TeamWorldHudSettingsResetDefaults() {
	g_optTeamHud = false;
	g_teamWorldNamesColor = RGB(210, 235, 255);
	g_teamWorldNamesSize = 14;
	g_optNativeWorldNames = false;
	g_optTeamWorldNames = false;
	g_optTeamWorldHud = false;
	g_worldNoticeTextureStyles = kWorldNoticeAllTextures;
	g_optWorldRockSkeet = false;
	WorldNoticeClearRockSkeet();
	g_optWorldWitchKill = false;
	g_optWorldTankKill = false;
	g_optWorldRescue = false;
	g_optWorldMeleeSkeet = false;
	g_optWorldLevel = false;
	g_optWorldSkeet = false;
	g_optWorldTongueCut = false;
	g_optWorldMeleeCrown = false;
	g_optWorldCrown = false;
	g_optWorldActionProgress = false;
	g_worldInteractionStyle = interaction_hud::kDefaultStyle;
	g_optWorldBileMark = false;
	g_optWorldTankSlayer = false;
	g_optWorldWitchStartle = false;
	g_optWorldBlackWhite = false;
	g_optWitchStartleHud = false;
	WitchStartleHudClear();
	WitchStartleHudResetPos();
	g_witchStartleHudFont = 20;
	g_witchStartleHudScale = 100;
	g_teamHudFont = 22;
	g_teamHudSel = kTeamHudSelSelf;
	g_teamHudStyle = 0;
	g_teamHudScale = 100;
	g_teamHudShow = kTeamHudShowAll;
	g_teamHudMaxOthers = kTeamHudCardMax;
	TeamHudResetPos();
	g_optBwSelfHud = false;
	BwSelfHudResetPos();
	g_bwSelfHudScale = 100;
	g_optHideAllWorldHud = false;
	DirHudResetPos();
}

struct TeamWorldHudSettingsReg {
	TeamWorldHudSettingsReg() {
		SkeetoSettingsRegister({ "team_world_hud", &TeamWorldHudSettingsSave, &TeamWorldHudSettingsLoad });
	}
};
static TeamWorldHudSettingsReg g_teamWorldHudSettingsReg;