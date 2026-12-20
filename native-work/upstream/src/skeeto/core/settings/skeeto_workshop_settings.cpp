#include "settings/skeeto_workshop_settings.h"
#include "settings/skeeto_settings_registry.h"
#include "platform/skeeto_workshop.h"

#include <cstdio>
#include <cstring>

extern bool g_optWorkshopUpdate;
extern char g_workshopId[24];

void WorkshopSettingsResetDefaults() {
	g_optWorkshopUpdate = true;
	strncpy(g_workshopId, kSkeetoWorkshopIdDefault, sizeof(g_workshopId) - 1);
	g_workshopId[sizeof(g_workshopId) - 1] = 0;
}

static bool WorkshopKeyOwned(const char* key) {
	return key && (!_strnicmp(key, "workshop_", 9));
}

static void WorkshopSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "workshop_update=%d\nworkshop_id=%s\n", g_optWorkshopUpdate ? 1 : 0, g_workshopId);
}

static void WorkshopSettingsLoad(const char* key, const char* value) {
	if (!WorkshopKeyOwned(key) || !value) return;
	int v = 0;
	if (!_stricmp(key, "workshop_update") && sscanf(value, "%d", &v) == 1) {
		g_optWorkshopUpdate = v != 0;
	} else if (!_stricmp(key, "workshop_id") && sscanf(value, "%23s", g_workshopId) == 1) {
		char cleaned[24]{};
		size_t j = 0;
		for (size_t i = 0; g_workshopId[i] && j + 1 < sizeof(cleaned); ++i) {
			const char c = g_workshopId[i];
			if ((c >= '0' && c <= '9') || c == '_') cleaned[j++] = c;
		}
		cleaned[j] = 0;
		strncpy(g_workshopId, cleaned, sizeof(g_workshopId) - 1);
		g_workshopId[sizeof(g_workshopId) - 1] = 0;
	}
}

struct WorkshopSettingsReg {
	WorkshopSettingsReg() {
		SkeetoSettingsRegister({ "workshop", &WorkshopSettingsSave, &WorkshopSettingsLoad, &WorkshopSettingsResetDefaults });
	}
};
static WorkshopSettingsReg g_workshopSettingsReg;