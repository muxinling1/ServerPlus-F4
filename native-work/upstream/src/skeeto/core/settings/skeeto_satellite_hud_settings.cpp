#include "settings/skeeto_satellite_hud_settings.h"
#include "hud/shared/skeeto_interaction_skin.h"
#include "hud/satellite/skeeto_shove_hud_skin.h"
#include "hud/satellite/skeeto_satellite_hud_externs.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_settings_registry.h"
#include "hud/satellite/skeeto_haz_hud.h"

#include <cstdio>
#include <cstring>

bool g_shoveHudTexture = shove_hud::kDefaultTexture;

static bool g_satHadRevLayoutFont = false;
static bool g_satHadAdrenLayoutFont = false;
static bool g_satHadShoveLayoutFont = false;
static bool g_satHadHazLayoutFont = false;
static bool g_satHadFinaleLayoutFont = false;

static bool SatelliteHudKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_strnicmp(key, "revivehud", 9)) return true;
	if (!_strnicmp(key, "interacthud", 11)) return true;
	if (!_strnicmp(key, "adrenhud", 8)) return true;
	if (!_strnicmp(key, "shovehud", 8)) return true;
	if (!_strnicmp(key, "firegatehud", 11)) return true;
	if (!_strnicmp(key, "haz_", 4)) return true;
	if (!_strnicmp(key, "hazhud_", 7)) return true;
	if (!_strnicmp(key, "finalehud_", 10)) return true;
	if (!_strnicmp(key, "tank_target_hud", 15)) return true;
	if (!_strnicmp(key, "damage_source_hud", 17)) return true;
	if (!_strnicmp(key, "friendly_fire_hud", 17)) return true;
	if (!_strnicmp(key, "world_ff_damage_num", 19)) return true;
	if (!_strnicmp(key, "si_aggro_hud", 12)) return true;
	if (!_strnicmp(key, "witch_rage_hud", 14)) return true;
	if (!_strnicmp(key, "witch_hp_hud", 12)) return true;
	if (!_strnicmp(key, "boss_dmg_board_hud", 18)) return true;
	if (!_strnicmp(key, "ignite_hud", 10)) return true;
	return !_strnicmp(key, "itemhud", 7);
}

void SatelliteHudSettingsLoadBegin() {
	g_satHadRevLayoutFont = false;
	g_satHadAdrenLayoutFont = false;
	g_satHadShoveLayoutFont = false;
	g_satHadHazLayoutFont = false;
	g_satHadFinaleLayoutFont = false;
}

void SatelliteHudSettingsLoadEnd() {
	if (!g_satHadRevLayoutFont) g_revHudLayoutFont = g_revHudFont;
	if (!g_satHadAdrenLayoutFont) g_adrenHudLayoutFont = g_adrenHudFont;
	if (!g_satHadShoveLayoutFont) g_shoveHudLayoutFont = g_shoveHudFont;
	if (!g_satHadHazLayoutFont) g_hazHudLayoutFont = g_hazHudFont;
	if (!g_satHadFinaleLayoutFont) g_finaleHudLayoutFont = g_finaleHudFont;
}

static bool SatelliteHudLoadSetting(const char* line) {
	if (!line) return false;
	int v = 0;
	if (sscanf(line, "revivehud_layout_font=%d", &v) == 1) {
		g_revHudLayoutFont = v;
		g_satHadRevLayoutFont = true;
		return true;
	}
	if (sscanf(line, "adrenhud_layout_font=%d", &v) == 1) {
		g_adrenHudLayoutFont = v;
		g_satHadAdrenLayoutFont = true;
		return true;
	}
	if (sscanf(line, "shovehud_layout_font=%d", &v) == 1) {
		g_shoveHudLayoutFont = v;
		g_satHadShoveLayoutFont = true;
		return true;
	}
	if (sscanf(line, "hazhud_layout_font=%d", &v) == 1) {
		g_hazHudLayoutFont = v;
		g_satHadHazLayoutFont = true;
		return true;
	}
	if (sscanf(line, "finalehud_layout_font=%d", &v) == 1) {
		g_finaleHudLayoutFont = v;
		g_satHadFinaleLayoutFont = true;
		return true;
	}
	if (sscanf(line, "revivehud=%d", &v) == 1) { g_optReviveHud = v != 0; return true; }
	if (sscanf(line, "interacthud=%d", &v) == 1) { g_optInteractHud = v != 0; return true; }
	if (sscanf(line, "interacthud_style=%d", &v) == 1) { g_selfInteractionStyle = interaction_hud::NormalizeStyle(v); return true; }
	if (sscanf(line, "interacthud_abs=%d", &v) == 1) { g_optInteractHudAbs = v != 0; return true; }
	if (sscanf(line, "interacthud_align=%d", &v) == 1) { g_optInteractHudAlign = v; return true; }
	if (sscanf(line, "interacthud_ox=%d", &v) == 1) { g_interactHudOffX = v; return true; }
	if (sscanf(line, "interacthud_oy=%d", &v) == 1) { g_interactHudOffY = v; return true; }
	if (sscanf(line, "interacthud_scale=%d", &v) == 1) {
		g_interactHudScale = v;
		ClampInteractHud();
		return true;
	}
	if (sscanf(line, "revivehud_abs=%d", &v) == 1) { g_revHudAbs = v != 0; return true; }
	if (sscanf(line, "revivehud_align=%d", &v) == 1) { g_revHudAlign = v; return true; }
	if (sscanf(line, "revivehud_offset_x=%d", &v) == 1) { g_revHudOffX = v; return true; }
	if (sscanf(line, "revivehud_offset_y=%d", &v) == 1) { g_revHudOffY = v; return true; }
	if (sscanf(line, "revivehud_font=%d", &v) == 1) { g_revHudFont = v; return true; }
	if (sscanf(line, "revivehud_scale=%d", &v) == 1) { g_revHudScale = v; return true; }
	if (sscanf(line, "tank_target_hud=%d", &v) == 1) { g_optTankTargetHud = v != 0; return true; }
	if (sscanf(line, "tank_target_hud_abs=%d", &v) == 1) { g_tankTargetHudAbs = v != 0; return true; }
	if (sscanf(line, "tank_target_hud_align=%d", &v) == 1) { g_tankTargetHudAlign = v; return true; }
	if (sscanf(line, "tank_target_hud_offset_x=%d", &v) == 1) { g_tankTargetHudOffX = v; return true; }
	if (sscanf(line, "tank_target_hud_offset_y=%d", &v) == 1) { g_tankTargetHudOffY = v; return true; }
	if (sscanf(line, "tank_target_hud_font=%d", &v) == 1) { g_tankTargetHudFont = v; return true; }
	if (sscanf(line, "tank_target_hud_scale=%d", &v) == 1) { g_tankTargetHudScale = v; return true; }
	if (sscanf(line, "damage_source_hud=%d", &v) == 1) { g_optDamageSourceHud = v != 0; return true; }
	if (sscanf(line, "damage_source_hud_mode=%d", &v) == 1) { g_damageSourceHudMode = v; return true; }
	if (sscanf(line, "damage_source_hud_abs=%d", &v) == 1) { g_damageSourceHudAbs = v != 0; return true; }
	if (sscanf(line, "damage_source_hud_align=%d", &v) == 1) { g_damageSourceHudAlign = v; return true; }
	if (sscanf(line, "damage_source_hud_offset_x=%d", &v) == 1) { g_damageSourceHudOffX = v; return true; }
	if (sscanf(line, "damage_source_hud_offset_y=%d", &v) == 1) { g_damageSourceHudOffY = v; return true; }
	if (sscanf(line, "damage_source_hud_font=%d", &v) == 1) { g_damageSourceHudFont = v; return true; }
	if (sscanf(line, "damage_source_hud_scale=%d", &v) == 1) { g_damageSourceHudScale = v; return true; }
	if (sscanf(line, "world_ff_damage_num=%d", &v) == 1) { g_optWorldFriendlyFireDmgNum = v != 0; return true; }
	if (sscanf(line, "friendly_fire_hud=%d", &v) == 1) { g_optFriendlyFireHud = v != 0; return true; }
	if (sscanf(line, "friendly_fire_hud_all=%d", &v) == 1) { g_friendlyFireHudAll = v != 0; return true; }
	if (sscanf(line, "friendly_fire_reverse_compat=%d", &v) == 1) { g_optFriendlyFireReverseCompat = v != 0; return true; }
	if (sscanf(line, "friendly_fire_hud_abs=%d", &v) == 1) { g_friendlyFireHudAbs = v != 0; return true; }
	if (sscanf(line, "friendly_fire_hud_align=%d", &v) == 1) { g_friendlyFireHudAlign = v; return true; }
	if (sscanf(line, "friendly_fire_hud_offset_x=%d", &v) == 1) { g_friendlyFireHudOffX = v; return true; }
	if (sscanf(line, "friendly_fire_hud_offset_y=%d", &v) == 1) { g_friendlyFireHudOffY = v; return true; }
	if (sscanf(line, "friendly_fire_hud_font=%d", &v) == 1) { g_friendlyFireHudFont = v; return true; }
	if (sscanf(line, "friendly_fire_hud_scale=%d", &v) == 1) { g_friendlyFireHudScale = v; return true; }
	if (sscanf(line, "si_aggro_hud=%d", &v) == 1) { g_optSiAggroHud = v != 0; return true; }
	if (sscanf(line, "si_aggro_hud_abs=%d", &v) == 1) { g_siAggroHudAbs = v != 0; return true; }
	if (sscanf(line, "si_aggro_hud_align=%d", &v) == 1) { g_siAggroHudAlign = v; return true; }
	if (sscanf(line, "si_aggro_hud_offset_x=%d", &v) == 1) { g_siAggroHudOffX = v; return true; }
	if (sscanf(line, "si_aggro_hud_offset_y=%d", &v) == 1) { g_siAggroHudOffY = v; return true; }
	if (sscanf(line, "si_aggro_hud_font=%d", &v) == 1) { g_siAggroHudFont = v; return true; }
	if (sscanf(line, "si_aggro_hud_scale=%d", &v) == 1) { g_siAggroHudScale = v; return true; }
	if (sscanf(line, "witch_rage_hud=%d", &v) == 1) { g_optWitchRageHud = v != 0; return true; }
	if (sscanf(line, "witch_rage_hud_wander=%d", &v) == 1) { g_witchRageHudWander = v != 0; return true; }
	if (sscanf(line, "witch_rage_hud_abs=%d", &v) == 1) { g_witchRageHudAbs = v != 0; return true; }
	if (sscanf(line, "witch_rage_hud_align=%d", &v) == 1) { g_witchRageHudAlign = v; return true; }
	if (sscanf(line, "witch_rage_hud_offset_x=%d", &v) == 1) { g_witchRageHudOffX = v; return true; }
	if (sscanf(line, "witch_rage_hud_offset_y=%d", &v) == 1) { g_witchRageHudOffY = v; return true; }
	if (sscanf(line, "witch_rage_hud_font=%d", &v) == 1) { g_witchRageHudFont = v; return true; }
	if (sscanf(line, "witch_rage_hud_scale=%d", &v) == 1) { g_witchRageHudScale = v; return true; }
	if (sscanf(line, "witch_hp_hud=%d", &v) == 1) { g_optWitchHpHud = v != 0; return true; }
	if (sscanf(line, "witch_hp_hud_abs=%d", &v) == 1) { g_witchHpHudAbs = v != 0; return true; }
	if (sscanf(line, "witch_hp_hud_align=%d", &v) == 1) { g_witchHpHudAlign = v; return true; }
	if (sscanf(line, "witch_hp_hud_offset_x=%d", &v) == 1) { g_witchHpHudOffX = v; return true; }
	if (sscanf(line, "witch_hp_hud_offset_y=%d", &v) == 1) { g_witchHpHudOffY = v; return true; }
	if (sscanf(line, "witch_hp_hud_font=%d", &v) == 1) { g_witchHpHudFont = v; return true; }
	if (sscanf(line, "witch_hp_hud_scale=%d", &v) == 1) { g_witchHpHudScale = v; return true; }
	if (sscanf(line, "boss_dmg_board_hud=%d", &v) == 1) { g_optBossDmgBoardHud = v != 0; return true; }
	if (sscanf(line, "boss_dmg_board_hud_abs=%d", &v) == 1) { g_bossDmgBoardHudAbs = v != 0; return true; }
	if (sscanf(line, "boss_dmg_board_hud_align=%d", &v) == 1) { g_bossDmgBoardHudAlign = v; return true; }
	if (sscanf(line, "boss_dmg_board_hud_offset_x=%d", &v) == 1) { g_bossDmgBoardHudOffX = v; return true; }
	if (sscanf(line, "boss_dmg_board_hud_offset_y=%d", &v) == 1) { g_bossDmgBoardHudOffY = v; return true; }
	if (sscanf(line, "boss_dmg_board_hud_font=%d", &v) == 1) { g_bossDmgBoardHudFont = v; return true; }
	if (sscanf(line, "boss_dmg_board_hud_scale=%d", &v) == 1) { g_bossDmgBoardHudScale = v; return true; }
	if (sscanf(line, "ignite_hud=%d", &v) == 1) { g_optIgniteHud = v != 0; return true; }
	if (sscanf(line, "ignite_hud_abs=%d", &v) == 1) { g_igniteHudAbs = v != 0; return true; }
	if (sscanf(line, "ignite_hud_align=%d", &v) == 1) { g_igniteHudAlign = v; return true; }
	if (sscanf(line, "ignite_hud_offset_x=%d", &v) == 1) { g_igniteHudOffX = v; return true; }
	if (sscanf(line, "ignite_hud_offset_y=%d", &v) == 1) { g_igniteHudOffY = v; return true; }
	if (sscanf(line, "ignite_hud_font=%d", &v) == 1) { g_igniteHudFont = v; return true; }
	if (sscanf(line, "ignite_hud_scale=%d", &v) == 1) { g_igniteHudScale = v; return true; }
	if (sscanf(line, "adrenhud=%d", &v) == 1) { g_optAdrenHud = v != 0; return true; }
	if (sscanf(line, "adrenhud_abs=%d", &v) == 1) { g_adrenHudAbs = v != 0; return true; }
	if (sscanf(line, "adrenhud_align=%d", &v) == 1) { g_adrenHudAlign = v; return true; }
	if (sscanf(line, "adrenhud_offset_x=%d", &v) == 1) { g_adrenHudOffX = v; return true; }
	if (sscanf(line, "adrenhud_offset_y=%d", &v) == 1) { g_adrenHudOffY = v; return true; }
	if (sscanf(line, "adrenhud_font=%d", &v) == 1) { g_adrenHudFont = v; return true; }
	if (sscanf(line, "adrenhud_scale=%d", &v) == 1) { g_adrenHudScale = v; return true; }
	if (sscanf(line, "shovehud=%d", &v) == 1) { g_optShoveHud = v != 0; return true; }
	if (sscanf(line, "shovehud_texture=%d", &v) == 1) { g_shoveHudTexture = v != 0; return true; }
	if (sscanf(line, "shovehud_abs=%d", &v) == 1) { g_shoveHudAbs = v != 0; return true; }
	if (sscanf(line, "shovehud_align=%d", &v) == 1) { g_shoveHudAlign = v; return true; }
	if (sscanf(line, "shovehud_offset_x=%d", &v) == 1) { g_shoveHudOffX = v; return true; }
	if (sscanf(line, "shovehud_offset_y=%d", &v) == 1) { g_shoveHudOffY = v; return true; }
	if (sscanf(line, "shovehud_font=%d", &v) == 1) { g_shoveHudFont = v; return true; }
	if (sscanf(line, "shovehud_scale=%d", &v) == 1) { g_shoveHudScale = v; return true; }
	if (sscanf(line, "firegatehud_reload=%d", &v) == 1) { g_fireGateHudReload = v != 0; return true; }
	if (sscanf(line, "firegatehud_fire=%d", &v) == 1) { g_fireGateHudFire = v != 0; return true; }
	if (sscanf(line, "firegatehud=%d", &v) == 1) { g_optFireGateHud = v != 0; return true; }
	if (sscanf(line, "firegatehud_abs=%d", &v) == 1) { g_fireGateHudAbs = v != 0; return true; }
	if (sscanf(line, "firegatehud_offset_x=%d", &v) == 1) { g_fireGateHudOffX = v; return true; }
	if (sscanf(line, "firegatehud_offset_y=%d", &v) == 1) { g_fireGateHudOffY = v; return true; }
	if (sscanf(line, "firegatehud_size=%d", &v) == 1) { g_fireGateHudSize = v; return true; }
	if (sscanf(line, "firegatehud_side=%d", &v) == 1) { g_fireGateHudSide = v; return true; }
	if (sscanf(line, "firegatehud_orbit=%d", &v) == 1) return true;
	if (sscanf(line, "haz_molotov=%d", &v) == 1) { g_optHazMolotov = v != 0; return true; }
	if (sscanf(line, "haz_bilejar=%d", &v) == 1) { g_optHazBileJar = v != 0; return true; }
	if (sscanf(line, "haz_spitter=%d", &v) == 1) { g_optHazSpitter = v != 0; return true; }
	if (sscanf(line, "haz_boomervomit=%d", &v) == 1) return true;
	if (sscanf(line, "hazhud_abs=%d", &v) == 1) { g_hazHudAbs = v != 0; return true; }
	if (sscanf(line, "hazhud_align=%d", &v) == 1) { g_hazHudAlign = v; return true; }
	if (sscanf(line, "hazhud_offset_x=%d", &v) == 1) { g_hazHudOffX = v; return true; }
	if (sscanf(line, "hazhud_offset_y=%d", &v) == 1) { g_hazHudOffY = v; return true; }
	if (sscanf(line, "hazhud_font=%d", &v) == 1) { g_hazHudFont = v; return true; }
	if (sscanf(line, "hazhud_scale=%d", &v) == 1) { g_hazHudScale = v; return true; }
	if (sscanf(line, "finalehud_abs=%d", &v) == 1) { g_finaleHudAbs = v != 0; return true; }
	if (sscanf(line, "finalehud_align=%d", &v) == 1) { g_finaleHudAlign = v; return true; }
	if (sscanf(line, "finalehud_offset_x=%d", &v) == 1) { g_finaleHudOffX = v; return true; }
	if (sscanf(line, "finalehud_offset_y=%d", &v) == 1) { g_finaleHudOffY = v; return true; }
	if (sscanf(line, "finalehud_font=%d", &v) == 1) { g_finaleHudFont = v; return true; }
	if (sscanf(line, "finalehud_scale=%d", &v) == 1) { g_finaleHudScale = v; return true; }
	if (sscanf(line, "itemhud=%d", &v) == 1) { g_optItemHud = v != 0; return true; }
	if (sscanf(line, "itemhud_abs=%d", &v) == 1) { g_itemHudAbs = v != 0; return true; }
	if (sscanf(line, "itemhud_align=%d", &v) == 1) { g_itemHudAlign = v; return true; }
	if (sscanf(line, "itemhud_offset_x=%d", &v) == 1) { g_itemHudOffX = v; return true; }
	if (sscanf(line, "itemhud_offset_y=%d", &v) == 1) { g_itemHudOffY = v; return true; }
	if (sscanf(line, "itemhud_scale=%d", &v) == 1) { g_itemHudScale = v; return true; }
	return false;
}

static void SatelliteHudSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"revivehud=%d\n"
		"interacthud=%d\n"
		"interacthud_style=%d\n"
		"interacthud_abs=%d\n"
		"interacthud_align=%d\n"
		"interacthud_ox=%d\n"
		"interacthud_oy=%d\n"
		"interacthud_scale=%d\n"
		"revivehud_abs=%d\n"
		"revivehud_align=%d\n"
		"revivehud_offset_x=%d\n"
		"revivehud_offset_y=%d\n"
		"revivehud_font=%d\n"
		"adrenhud=%d\n"
		"adrenhud_abs=%d\n"
		"adrenhud_align=%d\n"
		"adrenhud_offset_x=%d\n"
		"adrenhud_offset_y=%d\n"
		"adrenhud_font=%d\n"
		"shovehud=%d\n"
		"shovehud_texture=%d\n"
		"shovehud_abs=%d\n"
		"shovehud_align=%d\n"
		"shovehud_offset_x=%d\n"
		"shovehud_offset_y=%d\n"
		"shovehud_font=%d\n"
		"firegatehud=%d\n"
		"firegatehud_abs=%d\n"
		"firegatehud_offset_x=%d\n"
		"firegatehud_offset_y=%d\n"
		"firegatehud_size=%d\n"
		"firegatehud_side=%d\n"
		"haz_molotov=%d\n"
		"haz_bilejar=%d\n"
		"haz_spitter=%d\n"
		"hazhud_abs=%d\n"
		"hazhud_align=%d\n"
		"hazhud_offset_x=%d\n"
		"hazhud_offset_y=%d\n"
		"hazhud_font=%d\n"
		"finalehud_abs=%d\n"
		"finalehud_align=%d\n"
		"finalehud_offset_x=%d\n"
		"finalehud_offset_y=%d\n"
		"finalehud_font=%d\n",
		g_optReviveHud ? 1 : 0,
		g_optInteractHud ? 1 : 0,
		g_selfInteractionStyle,
		g_optInteractHudAbs ? 1 : 0,
		g_optInteractHudAlign,
		g_interactHudOffX,
		g_interactHudOffY,
		g_interactHudScale,
		g_revHudAbs ? 1 : 0,
		g_revHudAlign,
		g_revHudOffX,
		g_revHudOffY,
		g_revHudFont,
		g_optAdrenHud ? 1 : 0,
		g_adrenHudAbs ? 1 : 0,
		g_adrenHudAlign,
		g_adrenHudOffX,
		g_adrenHudOffY,
		g_adrenHudFont,
		g_optShoveHud ? 1 : 0,
		g_shoveHudTexture ? 1 : 0,
		g_shoveHudAbs ? 1 : 0,
		g_shoveHudAlign,
		g_shoveHudOffX,
		g_shoveHudOffY,
		g_shoveHudFont,
		g_optFireGateHud ? 1 : 0,
		g_fireGateHudAbs ? 1 : 0,
		g_fireGateHudOffX,
		g_fireGateHudOffY,
		g_fireGateHudSize,
		g_fireGateHudSide,
		g_optHazMolotov ? 1 : 0,
		g_optHazBileJar ? 1 : 0,
		g_optHazSpitter ? 1 : 0,
		g_hazHudAbs ? 1 : 0,
		g_hazHudAlign,
		g_hazHudOffX,
		g_hazHudOffY,
		g_hazHudFont,
		g_finaleHudAbs ? 1 : 0,
		g_finaleHudAlign,
		g_finaleHudOffX,
		g_finaleHudOffY,
		g_finaleHudFont);
	fprintf(f,
		"revivehud_scale=%d\n"
		"adrenhud_scale=%d\n"
		"shovehud_scale=%d\n"
		"hazhud_scale=%d\n"
		"finalehud_scale=%d\n",
		g_revHudScale, g_adrenHudScale, g_shoveHudScale, g_hazHudScale, g_finaleHudScale);
	fprintf(f,
		"revivehud_layout_font=%d\n"
		"adrenhud_layout_font=%d\n"
		"shovehud_layout_font=%d\n"
		"hazhud_layout_font=%d\n"
		"finalehud_layout_font=%d\n",
		g_revHudLayoutFont, g_adrenHudLayoutFont,
		g_shoveHudLayoutFont, g_hazHudLayoutFont, g_finaleHudLayoutFont);
	fprintf(f, "firegatehud_reload=%d\nfiregatehud_fire=%d\n", g_fireGateHudReload ? 1 : 0, g_fireGateHudFire ? 1 : 0);
	fprintf(f, "tank_target_hud=%d\ntank_target_hud_abs=%d\ntank_target_hud_align=%d\ntank_target_hud_offset_x=%d\ntank_target_hud_offset_y=%d\ntank_target_hud_font=%d\ntank_target_hud_scale=%d\n",
		g_optTankTargetHud ? 1 : 0, g_tankTargetHudAbs ? 1 : 0,
		g_tankTargetHudAlign, g_tankTargetHudOffX, g_tankTargetHudOffY,
		g_tankTargetHudFont, g_tankTargetHudScale);
	fprintf(f, "damage_source_hud=%d\ndamage_source_hud_mode=%d\ndamage_source_hud_abs=%d\ndamage_source_hud_align=%d\ndamage_source_hud_offset_x=%d\ndamage_source_hud_offset_y=%d\ndamage_source_hud_font=%d\ndamage_source_hud_scale=%d\n",
		g_optDamageSourceHud ? 1 : 0, g_damageSourceHudMode,
		g_damageSourceHudAbs ? 1 : 0, g_damageSourceHudAlign,
		g_damageSourceHudOffX, g_damageSourceHudOffY,
		g_damageSourceHudFont, g_damageSourceHudScale);
	fprintf(f, "world_ff_damage_num=%d\nfriendly_fire_hud=%d\nfriendly_fire_hud_all=%d\nfriendly_fire_reverse_compat=%d\nfriendly_fire_hud_abs=%d\nfriendly_fire_hud_align=%d\nfriendly_fire_hud_offset_x=%d\nfriendly_fire_hud_offset_y=%d\nfriendly_fire_hud_font=%d\nfriendly_fire_hud_scale=%d\n",
		g_optWorldFriendlyFireDmgNum ? 1 : 0, g_optFriendlyFireHud ? 1 : 0, g_friendlyFireHudAll ? 1 : 0,
		g_optFriendlyFireReverseCompat ? 1 : 0,
		g_friendlyFireHudAbs ? 1 : 0, g_friendlyFireHudAlign,
		g_friendlyFireHudOffX, g_friendlyFireHudOffY,
		g_friendlyFireHudFont, g_friendlyFireHudScale);
	fprintf(f, "si_aggro_hud=%d\nsi_aggro_hud_abs=%d\nsi_aggro_hud_align=%d\nsi_aggro_hud_offset_x=%d\nsi_aggro_hud_offset_y=%d\nsi_aggro_hud_font=%d\nsi_aggro_hud_scale=%d\n",
		g_optSiAggroHud ? 1 : 0, g_siAggroHudAbs ? 1 : 0, g_siAggroHudAlign,
		g_siAggroHudOffX, g_siAggroHudOffY, g_siAggroHudFont, g_siAggroHudScale);
	fprintf(f, "witch_rage_hud=%d\nwitch_rage_hud_wander=%d\nwitch_rage_hud_abs=%d\nwitch_rage_hud_align=%d\nwitch_rage_hud_offset_x=%d\nwitch_rage_hud_offset_y=%d\nwitch_rage_hud_font=%d\nwitch_rage_hud_scale=%d\n",
		g_optWitchRageHud ? 1 : 0, g_witchRageHudWander ? 1 : 0, g_witchRageHudAbs ? 1 : 0,
		g_witchRageHudAlign, g_witchRageHudOffX, g_witchRageHudOffY,
		g_witchRageHudFont, g_witchRageHudScale);
	fprintf(f, "witch_hp_hud=%d\nwitch_hp_hud_abs=%d\nwitch_hp_hud_align=%d\nwitch_hp_hud_offset_x=%d\nwitch_hp_hud_offset_y=%d\nwitch_hp_hud_font=%d\nwitch_hp_hud_scale=%d\n",
		g_optWitchHpHud ? 1 : 0, g_witchHpHudAbs ? 1 : 0, g_witchHpHudAlign,
		g_witchHpHudOffX, g_witchHpHudOffY, g_witchHpHudFont, g_witchHpHudScale);
	fprintf(f, "boss_dmg_board_hud=%d\nboss_dmg_board_hud_abs=%d\nboss_dmg_board_hud_align=%d\nboss_dmg_board_hud_offset_x=%d\nboss_dmg_board_hud_offset_y=%d\nboss_dmg_board_hud_font=%d\nboss_dmg_board_hud_scale=%d\n",
		g_optBossDmgBoardHud ? 1 : 0, g_bossDmgBoardHudAbs ? 1 : 0, g_bossDmgBoardHudAlign,
		g_bossDmgBoardHudOffX, g_bossDmgBoardHudOffY, g_bossDmgBoardHudFont, g_bossDmgBoardHudScale);
	fprintf(f, "ignite_hud=%d\nignite_hud_abs=%d\nignite_hud_align=%d\nignite_hud_offset_x=%d\nignite_hud_offset_y=%d\nignite_hud_font=%d\nignite_hud_scale=%d\n",
		g_optIgniteHud ? 1 : 0, g_igniteHudAbs ? 1 : 0, g_igniteHudAlign,
		g_igniteHudOffX, g_igniteHudOffY, g_igniteHudFont, g_igniteHudScale);
	fprintf(f,
		"itemhud=%d\n"
		"itemhud_abs=%d\n"
		"itemhud_align=%d\n"
		"itemhud_offset_x=%d\n"
		"itemhud_offset_y=%d\n"
		"itemhud_scale=%d\n",
		g_optItemHud ? 1 : 0, g_itemHudAbs ? 1 : 0, g_itemHudAlign,
		g_itemHudOffX, g_itemHudOffY, g_itemHudScale);
}

static void SatelliteHudSettingsLoad(const char* key, const char* value) {
	if (!SatelliteHudKeyOwned(key) || !value) return;
	char line[192];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	SatelliteHudLoadSetting(line);
}

void SatelliteHudSettingsResetDefaults() {
	g_optReviveHud = false;
	g_optInteractHud = false;
	g_selfInteractionStyle = interaction_hud::kDefaultStyle;
	g_optTankTargetHud = false;
	g_optDamageSourceHud = false;
	g_optFriendlyFireHud = false;
	g_friendlyFireHudAll = false;
	g_optFriendlyFireReverseCompat = false;
	g_optWorldFriendlyFireDmgNum = false;
	g_damageSourceHudMode = 0;
	g_optInteractHudAbs = false;
	g_optInteractHudAlign = 4;
	g_interactHudOffX = 0;
	g_interactHudOffY = 168;
	g_interactHudFont = 14;
	g_interactHudScale = 100;
	ReviveHudResetPos();
	TankTargetHudResetPos();
	DamageSourceHudResetPos();
	DamageSourceHudClear();
	FriendlyFireHudResetPos();
	FriendlyFireHudClear();
	g_friendlyFireHudFont = 18;
	g_friendlyFireHudScale = 100;
	g_optSiAggroHud = false;
	g_optWitchRageHud = false;
	g_optWitchHpHud = false;
	g_optBossDmgBoardHud = false;
	g_optIgniteHud = false;
	g_witchRageHudWander = true;
	SiAggroHudResetPos();
	WitchRageHudResetPos();
	WitchHpHudResetPos();
	BossDmgBoardResetPos();
	IgniteHudResetPos();
	g_siAggroHudFont = 20;
	g_siAggroHudScale = 100;
	g_witchRageHudFont = 18;
	g_witchRageHudScale = 100;
	g_witchHpHudFont = 18;
	g_witchHpHudScale = 100;
	g_bossDmgBoardHudFont = 18;
	g_bossDmgBoardHudScale = 100;
	g_igniteHudFont = 18;
	g_igniteHudScale = 100;
	SiAggroHudClear();
	WitchRageHudClear();
	WitchHpHudClear();
	BossDmgBoardClear();
	IgniteHudClear();
	g_tankTargetHudFont = 20;
	g_tankTargetHudScale = 100;
	g_revHudFont = 20;
	g_optAdrenHud = false;
	AdrenHudResetPos();
	g_adrenHudFont = 28;
	g_optShoveHud = false;
	g_shoveHudTexture = shove_hud::kDefaultTexture;
	ShoveHudResetPos();
	g_shoveHudFont = 18;
	g_optFireGateHud = false;
	g_fireGateHudReload = g_fireGateHudFire = true;
	FireGateHudResetPos();
	g_fireGateHudSize = 56;
	g_fireGateHudSide = 0;
	g_optHazMolotov = false;
	g_optHazBileJar = false;
	g_optHazSpitter = false;
	HazHudResetPos();
	g_hazHudFont = 16;
	HazHudClearZones();
	g_optItemHud = false;
	g_itemHudAlign = 4;
	g_itemHudAbs = false;
	g_itemHudOffX = 150;
	g_itemHudOffY = 90;
	g_itemHudScale = 100;
	g_itemHudNade = g_itemHudKit = g_itemHudPills = 0;
	g_itemHudSampleAt = 0;
	g_finaleHudFont = 15;
}

struct SatelliteHudSettingsReg {
	SatelliteHudSettingsReg() {
		SkeetoSettingsRegister({ "satellite_hud", &SatelliteHudSettingsSave, &SatelliteHudSettingsLoad });
	}
};
static SatelliteHudSettingsReg g_satelliteHudSettingsReg;
