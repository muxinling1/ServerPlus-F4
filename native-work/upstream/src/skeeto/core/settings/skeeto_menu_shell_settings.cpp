#include "settings/skeeto_menu_shell_settings.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "shared/skeeto_ui_text.h"

#include <cstdio>
#include <cstring>

int g_uiLang = 0;
bool g_optSound = false;
bool g_optDebugLog = false;
bool g_optIcon = false;

int g_uiSizePct = 100;
int g_uiAlignX = 0;
int g_uiAlignY = 1;
int g_uiBgAlpha = 90;
int g_uiBg = 0;
int g_uiText = 0;
int g_uiTitle = 0;
int g_uiFont = 20;
int g_uiOutline = 1;

bool g_menuDefaultBindDone = false;
bool g_optForceMenuBind = true;
bool g_optKbListSection = true;
bool g_optPluginPlatform = false;

void MenuShellSettingsResetDefaults() {
	g_uiLang = 0;
	g_optSound = false;
	g_optDebugLog = false;
	g_optSfxVol = 100;
	g_optIcon = false;
	g_optKbListSection = true;
	g_optPluginPlatform = false;
}

void MenuShellClampStyle() {
	if (g_uiSizePct < 50) g_uiSizePct = 50;
	if (g_uiSizePct > 100) g_uiSizePct = 100;
	if (g_uiAlignX < 0) g_uiAlignX = 0;
	if (g_uiAlignX > 2) g_uiAlignX = 2;
	if (g_uiAlignY < 0) g_uiAlignY = 0;
	if (g_uiAlignY > 2) g_uiAlignY = 2;
	if (g_uiBgAlpha < 30) g_uiBgAlpha = 30;
	if (g_uiBgAlpha > 100) g_uiBgAlpha = 100;
	if (g_uiBg < 0) g_uiBg = 0;
	if (g_uiBg >= kUiBgCount) g_uiBg = kUiBgCount - 1;
	if (g_uiText < 0) g_uiText = 0;
	if (g_uiText >= kUiTextCount) g_uiText = kUiTextCount - 1;
	if (g_uiTitle < 0) g_uiTitle = 0;
	if (g_uiTitle >= kUiTitleCount) g_uiTitle = kUiTitleCount - 1;
	if (g_uiFont < 14) g_uiFont = 14;
	if (g_uiFont > 28) g_uiFont = 28;
	g_uiOutline = g_uiOutline ? 1 : 0;
}

void MenuShellClampSfxVol() {
	if (g_optSfxVol < 0) g_optSfxVol = 0;
	if (g_optSfxVol > 100) g_optSfxVol = 100;
}

static bool MenuShellKeyOwned(const char* key) {
	if (!key || !key[0]) return false;
	if (!_strnicmp(key, "menu_", 5)) return true;
	return !_stricmp(key, "ui_lang")
		|| !_stricmp(key, "sound")
		|| !_stricmp(key, "debug_log")
		|| !_stricmp(key, "sfx_volume")
		|| !_stricmp(key, "icon")
		|| !_stricmp(key, "kb_list_section")
		|| !_stricmp(key, "plugin_platform");
}

static void MenuShellSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "ui_lang=%s\n", UiSettingName(g_uiLang));
	fprintf(f, "sound=%d\n", g_optSound ? 1 : 0);
	fprintf(f, "debug_log=%d\n", g_optDebugLog ? 1 : 0);
	fprintf(f, "sfx_volume=%d\n", g_optSfxVol);
	fprintf(f, "icon=%d\n", g_optIcon ? 1 : 0);
	fprintf(f,
		"menu_default_bind=%d\n"
		"menu_force_bind=%d\n"
		"menu_size=%d\n"
		"menu_align_x=%d\n"
		"menu_align_y=%d\n"
		"menu_bg_alpha=%d\n"
		"menu_bg=%d\n"
		"menu_text=%d\n"
		"menu_title=%d\n"
		"menu_font=%d\n"
		"menu_outline=%d\n",
		g_menuDefaultBindDone ? 1 : 0,
		g_optForceMenuBind ? 1 : 0,
		g_uiSizePct,
		g_uiAlignX,
		g_uiAlignY,
		g_uiBgAlpha,
		g_uiBg,
		g_uiText,
		g_uiTitle,
		g_uiFont,
		g_uiOutline ? 1 : 0);
	fprintf(f, "kb_list_section=%d\n", g_optKbListSection ? 1 : 0);
	fprintf(f, "plugin_platform=%d\n", g_optPluginPlatform ? 1 : 0);
}

static void MenuShellSettingsLoad(const char* key, const char* value) {
	if (!MenuShellKeyOwned(key) || !value) return;
	int v = 0;
	char language[16]{};
	if (!_stricmp(key, "ui_lang") && sscanf(value, "%15s", language) == 1) {
		g_uiLang = UiParseSetting(language);
	} else if (!_stricmp(key, "sound") && sscanf(value, "%d", &v) == 1) {
		g_optSound = v != 0;
	} else if (!_stricmp(key, "debug_log") && sscanf(value, "%d", &v) == 1) {
		g_optDebugLog = v != 0;
	} else if (!_stricmp(key, "sfx_volume") && sscanf(value, "%d", &v) == 1) {
		g_optSfxVol = v;
		MenuShellClampSfxVol();
	} else if (!_stricmp(key, "icon") && sscanf(value, "%d", &v) == 1) {
		g_optIcon = v != 0;
	} else if (!_stricmp(key, "menu_default_bind") && sscanf(value, "%d", &v) == 1) {
		g_menuDefaultBindDone = v != 0;
	} else if (!_stricmp(key, "menu_force_bind") && sscanf(value, "%d", &v) == 1) {
		g_optForceMenuBind = v != 0;
	} else if (!_stricmp(key, "menu_size") && sscanf(value, "%d", &v) == 1) {
		g_uiSizePct = v;
	} else if (!_stricmp(key, "menu_align_x") && sscanf(value, "%d", &v) == 1) {
		g_uiAlignX = v;
	} else if (!_stricmp(key, "menu_align_y") && sscanf(value, "%d", &v) == 1) {
		g_uiAlignY = v;
	} else if (!_stricmp(key, "menu_bg_alpha") && sscanf(value, "%d", &v) == 1) {
		g_uiBgAlpha = v;
	} else if (!_stricmp(key, "menu_bg") && sscanf(value, "%d", &v) == 1) {
		g_uiBg = v;
	} else if (!_stricmp(key, "menu_text") && sscanf(value, "%d", &v) == 1) {
		g_uiText = v;
	} else if (!_stricmp(key, "menu_title") && sscanf(value, "%d", &v) == 1) {
		g_uiTitle = v;
	} else if (!_stricmp(key, "menu_font") && sscanf(value, "%d", &v) == 1) {
		g_uiFont = v;
	} else if (!_stricmp(key, "menu_outline") && sscanf(value, "%d", &v) == 1) {
		g_uiOutline = v != 0;
	} else if (!_stricmp(key, "kb_list_section") && sscanf(value, "%d", &v) == 1) {
		g_optKbListSection = v != 0;
	} else if (!_stricmp(key, "plugin_platform") && sscanf(value, "%d", &v) == 1) {
		g_optPluginPlatform = v != 0;
	}
}

struct MenuShellSettingsReg {
	MenuShellSettingsReg() {
		SkeetoSettingsRegister({ "menu_shell", &MenuShellSettingsSave, &MenuShellSettingsLoad, &MenuShellSettingsResetDefaults });
	}
};
static MenuShellSettingsReg g_menuShellSettingsReg;