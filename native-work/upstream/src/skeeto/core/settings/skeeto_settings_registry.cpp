#include "settings/skeeto_settings_registry.h"

#include <cstring>

static SkeetoSettingsModule g_mods[kSkeetoSettingsMaxModules]{};
static int g_modN = 0;

static SkeetoSettingsRegistrationFailure g_firstFailure{};

static bool RejectRegistration(const char* module, const char* reason) {
	if (!g_firstFailure.reason) g_firstFailure = {module, reason};
	return false;
}

bool SkeetoSettingsRegister(const SkeetoSettingsModule& mod) {
	if (!mod.name || !mod.name[0]) return RejectRegistration("(unnamed)", "missing name");
	if (!mod.save && !mod.load) return RejectRegistration(mod.name, "missing persistence callbacks");
	for (int i = 0; i < g_modN; ++i) {
		if (!_stricmp(g_mods[i].name, mod.name))
			return RejectRegistration(mod.name, "duplicate name");
	}
	if (g_modN >= kSkeetoSettingsMaxModules) return RejectRegistration(mod.name, "registry full");
	g_mods[g_modN++] = mod;
	return true;
}

SkeetoSettingsRegistrationFailure SkeetoSettingsFirstRegistrationFailure() {
	return g_firstFailure;
}

void SkeetoSettingsResetAll() {
	for (int i = 0; i < g_modN; ++i) {
		if (g_mods[i].reset)
			g_mods[i].reset();
	}
}

bool SkeetoSettingsSaveAll(FILE* f) {
	if (!f || g_firstFailure.reason) return false;
	for (int i = 0; i < g_modN; ++i) {
		if (g_mods[i].save)
			g_mods[i].save(f);
	}
	return true;
}

void SkeetoSettingsLoadDispatch(const char* key, const char* value) {
	if (!key || !key[0]) return;
	for (int i = 0; i < g_modN; ++i) {
		if (g_mods[i].load)
			g_mods[i].load(key, value);
	}
}

int SkeetoSettingsModuleCount() {
	return g_modN;
}

void SkeetoSettingsLoadLine(const char* line) {
	const char* equal = strchr(line, '=');
	if (!equal || equal == line) return;
	char key[128];
	const auto length = static_cast<std::size_t>(equal - line);
	const auto count = length < sizeof(key) ? length : sizeof(key) - 1;
	memcpy(key, line, count);
	key[count] = 0;
	SkeetoSettingsLoadDispatch(key, equal + 1);
}
