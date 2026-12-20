#pragma once
// Modules register during process startup. Callback order across modules is unspecified.
#include <cstdio>

using SkeetoSettingsResetFn = void (*)();
using SkeetoSettingsSaveFn = void (*)(FILE* f);
using SkeetoSettingsLoadFn = void (*)(const char* key, const char* value);

struct SkeetoSettingsModule {
	const char* name;
	SkeetoSettingsSaveFn save; // may be null
	SkeetoSettingsLoadFn load; // may be null; called for every key=value line
	SkeetoSettingsResetFn reset = nullptr; // independent defaults before the first key is read
};

// Bounded table; modules register at process init (before first LoadSettings).
constexpr int kSkeetoSettingsMaxModules = 128;

struct SkeetoSettingsRegistrationFailure {
	const char* module;
	const char* reason;
};

bool SkeetoSettingsRegister(const SkeetoSettingsModule& mod);
SkeetoSettingsRegistrationFailure SkeetoSettingsFirstRegistrationFailure();
void SkeetoSettingsResetAll();
bool SkeetoSettingsSaveAll(FILE* f);
void SkeetoSettingsLoadDispatch(const char* key, const char* value);
void SkeetoSettingsLoadLine(const char* line); // Preserve the original value, including its line ending.
int SkeetoSettingsModuleCount();
