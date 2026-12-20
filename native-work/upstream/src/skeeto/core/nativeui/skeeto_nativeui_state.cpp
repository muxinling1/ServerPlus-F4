#include "settings/skeeto_nativeui_settings.h"

#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

int g_nativeUiMenuSelection[2] = {};
SRWLOCK g_nativeUiConfigLock = SRWLOCK_INIT;
sknativeui::Config g_nativeUiConfig[2] = { sknativeui::Defaults(0), sknativeui::Defaults(1) };
std::atomic_uint g_nativeUiRevision[2]{ {1}, {1} };
std::atomic_uint g_nativeUiWanted{ 0 };
std::atomic_int g_nativeUiStatus[2]{};
std::atomic_uint g_nativeUiBindings[2]{};

static void NativeUiSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	char line[160];
	if (snprintf(line, sizeof(line), "%s=%s", key, value) < 0) return;
	NativeUiLoadLine(line);
}

struct NativeUiSettingsReg {
	NativeUiSettingsReg() {
		SkeetoSettingsRegister({ "native_ui", &NativeUiSave, &NativeUiSettingsLoad });
	}
};
static NativeUiSettingsReg g_nativeUiSettingsReg;