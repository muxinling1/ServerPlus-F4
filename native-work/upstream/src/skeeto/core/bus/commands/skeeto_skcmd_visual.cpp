#include "bus/commands/skeeto_skcmd_helpers.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/commands/skeeto_skcmd_visual_bus_externs.h"
#include "clientux/system/skeeto_bot_names.h"
#include "platform/skeeto_plugins.h"
#include "clientux/system/skeeto_spotlight.h"
#include "tab/skeeto_tab_board_state.h"
#include "settings/skeeto_chapstats_settings.h"
#include "settings/skeeto_glow_settings.h"
#include "shared/skeeto_survivor_glow_palette.h"
#include "bus/skeeto_survivor_glow_bus.h"
#include "settings/skeeto_settings_file_save.h"
#include "menu/pages/skeeto_client_feature_menu_externs.h"
#include "settings/skeeto_client_visual_settings.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "tab/skeeto_panel_draw.h"
#include <Windows.h>
#include <cctype>
#include <cstdio>
#include <cstring>

inline int SkCmdArgC(const int* cmd) { return CmdArgC(cmd); }
inline const char* SkCmdArg(const int* cmd, int i) { return CmdArg(cmd, i); }

bool WorldNamesParseInt(const char* text, int lo, int hi, int* out);

bool SurvivorGlowParseHex(const char* s, int* out) {
	if (!s || !out) return false;
	if (*s == '#') ++s;
	else if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
	if (strlen(s) != 6) return false;
	for (int i = 0; i < 6; ++i) if (!isxdigit((unsigned char)s[i])) return false;
	const unsigned rgb = strtoul(s, nullptr, 16);
	*out = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
	return true;
}

void SkCmd_SurvivorGlow(int* cmd, int character, const char* commandName) {
	if (character < 0 || character >= kTeamHudCharMax) return;
	bool changed = false;
	if (CmdArgC(cmd) >= 2) {
		const char* a = CmdArg(cmd, 1);
		int color = -1;
		if (!_stricmp(a, "default") || !_stricmp(a, "server") || !_stricmp(a, "off") || !strcmp(a, "-1")) {
			color = -1;
			changed = true;
		} else if (!_stricmp(a, "preset") || !_stricmp(a, "skt")) {
			color = kSurvivorGlowPreset[character];
			changed = true;
		} else if (CmdArgC(cmd) >= 4) {
			const int r = atoi(CmdArg(cmd, 1));
			const int g = atoi(CmdArg(cmd, 2));
			const int b = atoi(CmdArg(cmd, 3));
			if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
				color = RGB(r, g, b);
				changed = true;
			}
		} else if (SurvivorGlowParseHex(a, &color)) {
			changed = true;
		}
		if (changed) {
			g_survivorGlowColor[character] = color;
			SurvivorGlowConfigChanged();
			SaveSettings();
		}
	}
	const int color = g_survivorGlowColor[character];
	char b[192]{};
	if (color < 0)
		snprintf(b, sizeof(b), "%s default  (RGB: %s R G B | preset | default)", commandName, commandName);
	else
		snprintf(b, sizeof(b), "%s %d %d %d  (#%02X%02X%02X)", commandName,
			color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF,
			color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF);
	ConEcho(b);
}

void SkCmd_Plugins(int* cmd) {
    const int argc=CmdArgC(cmd);const char* action=CmdArg(cmd,1);
    if(argc==2 && !_stricmp(action,"status")){
        const auto c=skplugins::Stats();char text[320]{};
        snprintf(text,sizeof(text),"[Skeeto plugins] next_start=%d started=%d loading=%d count=%u limit=%d loads=%u init=%u builds=%u actions=%u pending=%d",
            g_optPluginPlatform?1:0,skplugins::Started()?1:0,skplugins::Loading()?1:0,skplugins::Count(),skplugins::Limited()?1:0,
            c.loads,c.inits,c.builds,c.actions,skplugins::Pending()?1:0);ConEcho(text);
        for(unsigned i=0;i<skplugins::Count();++i){const auto* p=skplugins::At(i);
            snprintf(text,sizeof(text),"[Skeeto plugins] slot=%u id=%s state=%u error=%u menu=%d",i+1,p->id,(unsigned)p->state,p->error,p->hasMenu?1:0);ConEcho(text);}
        return;
    }
    if(argc==2 && (!_stricmp(action,"on") || !_stricmp(action,"off"))){
        g_optPluginPlatform=!_stricmp(action,"on");RequestDeferredSettingsSave(GetTickCount()+400);MenuMarkDirty();
        ConEcho("[Skeeto plugins] Startup setting changed; takes effect after a full game restart.");return;
    }
    if(argc==2 && !_stricmp(action,"refresh")){PluginMenuRefresh();return;}
    if(argc==1 || (argc==2 && !_stricmp(action,"open"))){
        if(!g_menuVisible)MenuToggle();
        if(g_menuVisible){MenuReturnReset();g_menuPage=kMenuPagePluginPlatform;g_menuSub=0;MenuMarkDirty();}
        return;
    }
    ConEcho("skeeto_plugins: open | status | on | off | refresh (on/off apply next process)");
}
void SkCmd_WorldNamesColor(int* cmd) {
 const int argc=CmdArgC(cmd);
 if(argc==2&&!_stricmp(CmdArg(cmd,1),"default")) g_teamWorldNamesColor=RGB(210,235,255);
 else if(argc==4) {
  int r=0,g=0,b=0;
  if(!WorldNamesParseInt(CmdArg(cmd,1),0,255,&r)||!WorldNamesParseInt(CmdArg(cmd,2),0,255,&g)||!WorldNamesParseInt(CmdArg(cmd,3),0,255,&b)) {ConEcho("[Skeeto] Usage: skeeto_world_names_color R G B (0..255) | default");return;}
  g_teamWorldNamesColor=RGB(r,g,b);
 } else if(argc!=1) {ConEcho("[Skeeto] Usage: skeeto_world_names_color R G B | default");return;}
 if(argc!=1) SaveSettings();
 char out[128]{};snprintf(out,sizeof(out),"skeeto_world_names_color %d %d %d",GetRValue(g_teamWorldNamesColor),GetGValue(g_teamWorldNamesColor),GetBValue(g_teamWorldNamesColor));ConEcho(out);
}
void SkCmd_WorldNamesSize(int* cmd) {
 if(CmdArgC(cmd)==2) {
  int value=0;
  if(!_stricmp(CmdArg(cmd,1),"default")) value=14;
  else if(!WorldNamesParseInt(CmdArg(cmd,1),12,22,&value)) {ConEcho("[Skeeto] Usage: skeeto_world_names_size 12..22 | default");return;}
  g_teamWorldNamesSize=(value+1)&~1;SaveSettings();
 } else if(CmdArgC(cmd)!=1) {ConEcho("[Skeeto] Usage: skeeto_world_names_size 12..22 | default");return;}
 char out[96]{};snprintf(out,sizeof(out),"skeeto_world_names_size %d",g_teamWorldNamesSize);ConEcho(out);
}
void SkCmd_GlowNick(int* c)     { SkCmd_SurvivorGlow(c, 0, "skeeto_glow_nick"); }
void SkCmd_GlowRochelle(int* c) { SkCmd_SurvivorGlow(c, 1, "skeeto_glow_rochelle"); }
void SkCmd_GlowCoach(int* c)    { SkCmd_SurvivorGlow(c, 2, "skeeto_glow_coach"); }
void SkCmd_GlowEllis(int* c)    { SkCmd_SurvivorGlow(c, 3, "skeeto_glow_ellis"); }
void SkCmd_GlowBill(int* c)     { SkCmd_SurvivorGlow(c, 4, "skeeto_glow_bill"); }
void SkCmd_GlowZoey(int* c)     { SkCmd_SurvivorGlow(c, 5, "skeeto_glow_zoey"); }
void SkCmd_GlowFrancis(int* c)  { SkCmd_SurvivorGlow(c, 6, "skeeto_glow_francis"); }
void SkCmd_GlowLouis(int* c)    { SkCmd_SurvivorGlow(c, 7, "skeeto_glow_louis"); }
void SkCmd_Spotlight(int*) {
	SpotlightVisionSetEnabled(!g_optSpotlightVision, true);
	ConEcho(g_optSpotlightVision
		? "[Skeeto] Spotlight Vision: ON"
		: "[Skeeto] Spotlight Vision: OFF");
}
void SkCmd_SpotlightBrightness(int* cmd) {
	if (CmdArgC(cmd) >= 2) {
		int v = 0;
		if (!SkCmdParseBoundedAt(cmd, 1, kSpotlightBrightnessMin, kSpotlightBrightnessMax, &v)) {
			ConEcho("usage: skeeto_spotlight_brightness 20-200");
			return;
		}
		g_spotlightBrightnessPct = v;
		SaveSettings();
	}
	char b[96]{};
	snprintf(b, sizeof(b), "[Skeeto] Spotlight brightness: %d%%", g_spotlightBrightnessPct);
	ConEcho(b);
}
void SkCmd_SpotlightRadius(int* cmd) {
	if (CmdArgC(cmd) >= 2) {
		int v = 0;
		if (!SkCmdParseBoundedAt(cmd, 1, kSpotlightRadiusMin, kSpotlightRadiusMax, &v)) {
			ConEcho("usage: skeeto_spotlight_radius 250-1200");
			return;
		}
		g_spotlightRadius = v;
		SaveSettings();
	}
	char b[96]{};
	snprintf(b, sizeof(b), "[Skeeto] Spotlight radius: %d", g_spotlightRadius);
	ConEcho(b);
}
void SkCmd_SpotlightColor(int* cmd) {
	if (CmdArgC(cmd) >= 2) {
		int r = 0, g = 0, b = 0;
		if (CmdArgC(cmd) != 4
			|| !SkCmdParseBoundedAt(cmd, 1, 0, 255, &r)
			|| !SkCmdParseBoundedAt(cmd, 2, 0, 255, &g)
			|| !SkCmdParseBoundedAt(cmd, 3, 0, 255, &b)) {
			ConEcho("usage: skeeto_spotlight_color R G B  (0-255)");
			return;
		}
		g_spotlightColorR = r;
		g_spotlightColorG = g;
		g_spotlightColorB = b;
		SaveSettings();
	}
	char out[112]{};
	snprintf(out, sizeof(out), "[Skeeto] Spotlight color: %d %d %d",
		g_spotlightColorR, g_spotlightColorG, g_spotlightColorB);
	ConEcho(out);
}
void SkCmdPanelBgRgb(int* cmd, PanelStyle* style, const char* command) {
	if (!style || !command) return;
	if (CmdArgC(cmd) == 1) {
		char out[128]{};
		snprintf(out, sizeof(out), "[Skeeto] %s: %d %d %d", command, style->cr, style->cg, style->cb);
		ConEcho(out);
		return;
	}
	int r = 0, g = 0, b = 0;
	if (CmdArgC(cmd) != 4
		|| !SkCmdParseBoundedAt(cmd, 1, 0, 255, &r)
		|| !SkCmdParseBoundedAt(cmd, 2, 0, 255, &g)
		|| !SkCmdParseBoundedAt(cmd, 3, 0, 255, &b)) {
		char usage[128]{};
		snprintf(usage, sizeof(usage), "usage: %s R G B  (0-255)", command);
		ConEcho(usage);
		return;
	}
	style->cr = r;
	style->cg = g;
	style->cb = b;
	style->bg = kPsBgCustom;
	SaveSettings();
	MenuMarkDirty();
	char out[128]{};
	snprintf(out, sizeof(out), "[Skeeto] %s: %d %d %d", command, r, g, b);
	ConEcho(out);
}
void SkCmd_TabBoardBgRgb(int* cmd) {
	SkCmdPanelBgRgb(cmd, &TabBoardDisplay().style, "skeeto_tab_board_bg_rgb");
}
void SkCmd_ChapterStatsBgRgb(int* cmd) {
	SkCmdPanelBgRgb(cmd, &g_chapStatsSettings.style, "skeeto_chapter_stats_bg_rgb");
}
void SkCmd_BotNamesToggle(int* cmd) {
	if (CmdArgC(cmd) >= 2) {
		const char* value = CmdArg(cmd, 1);
		if (!strcmp(value, "1") || !_stricmp(value, "on"))
			g_optClientBotNames = true;
		else if (!strcmp(value, "0") || !_stricmp(value, "off"))
			g_optClientBotNames = false;
		else {
			ConEcho("usage: skeeto_bot_names 1|0");
			return;
		}
		SaveSettings();
		MenuMarkDirty();
	}
	ConEcho(g_optClientBotNames
		? "[Skeeto] Custom BOT names: ON"
		: "[Skeeto] Custom BOT names: OFF");
}

static void SkCmd_BotName(int* cmd, int role, const char* commandName) {
	if (role < 0 || role >= kBotNameCount || !commandName) return;
	if (CmdArgC(cmd) != 2) {
		char usage[192]{};
		snprintf(usage, sizeof(usage), "usage: %s \"name\"  |  %s reset",
			commandName, commandName);
		ConEcho(usage);
		return;
	}
	const char* value = CmdArg(cmd, 1);
	if (!_stricmp(value, "reset")) {
		BotNameResetValue(role);
		SaveSettings();
		MenuMarkDirty();
		ConEcho("[Skeeto] BOT name reset; game/mod localization will be used.");
		Log("bot names: console reset role=%s", kBotNameDefs[role].setting);
		return;
	}
	if (!BotNameAssignUtf8Value(role, value)) {
		ConEcho("[Skeeto] Invalid BOT name: use valid UTF-8 text, 1-23 characters, no line breaks.");
		return;
	}
	SaveSettings();
	MenuMarkDirty();
	ConEcho(g_optClientBotNames
		? "[Skeeto] BOT name saved and active."
		: "[Skeeto] BOT name saved; enable with skeeto_bot_names 1.");
	Log("bot names: console applied role=%s enabled=%d", kBotNameDefs[role].setting,
		g_optClientBotNames ? 1 : 0);
}

void SkCmd_BotNameNick(int* c)     { SkCmd_BotName(c, 0, "skeeto_bot_name_nick"); }
void SkCmd_BotNameRochelle(int* c) { SkCmd_BotName(c, 1, "skeeto_bot_name_rochelle"); }
void SkCmd_BotNameCoach(int* c)    { SkCmd_BotName(c, 2, "skeeto_bot_name_coach"); }
void SkCmd_BotNameEllis(int* c)    { SkCmd_BotName(c, 3, "skeeto_bot_name_ellis"); }
void SkCmd_BotNameBill(int* c)     { SkCmd_BotName(c, 4, "skeeto_bot_name_bill"); }
void SkCmd_BotNameZoey(int* c)     { SkCmd_BotName(c, 5, "skeeto_bot_name_zoey"); }
void SkCmd_BotNameFrancis(int* c)  { SkCmd_BotName(c, 6, "skeeto_bot_name_francis"); }
void SkCmd_BotNameLouis(int* c)    { SkCmd_BotName(c, 7, "skeeto_bot_name_louis"); }
