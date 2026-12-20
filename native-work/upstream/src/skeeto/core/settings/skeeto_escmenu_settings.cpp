#include "settings/skeeto_escmenu_settings.h"
#include "ui_esc/skeeto_escui_editor.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

bool g_optSktCvarRemember = true;

void EscMenuSettingsResetDefaults() {
	EscUiLoadEnabled(false);
	g_optSktCvarRemember = true;
}

static bool EscMenuKeyOwned(const char* key) {
	return key && (!_stricmp(key, "escmenu_ui") || !_stricmp(key, "escmenu_cvar_remember"));
}

static void EscMenuSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "escmenu_ui=%d\nescmenu_cvar_remember=%d\n", EscUiEnabled() ? 1 : 0, g_optSktCvarRemember ? 1 : 0);
}

static void EscMenuSettingsLoad(const char* key, const char* value) {
	if (!EscMenuKeyOwned(key) || !value) return;
	int v = 0;
	if (!_stricmp(key, "escmenu_ui") && sscanf(value, "%d", &v) == 1)
		EscUiLoadEnabled(v != 0);
	else if (!_stricmp(key, "escmenu_cvar_remember") && sscanf(value, "%d", &v) == 1)
		g_optSktCvarRemember = v != 0;
}

struct EscMenuSettingsReg {
	EscMenuSettingsReg() {
		SkeetoSettingsRegister({ "escmenu", &EscMenuSettingsSave, &EscMenuSettingsLoad });
	}
};
static EscMenuSettingsReg g_escMenuSettingsReg;