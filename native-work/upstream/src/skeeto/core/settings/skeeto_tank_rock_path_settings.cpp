#include "hud/world/skeeto_tank_rock_path.h"
#include "settings/skeeto_settings_registry.h"
#include <atomic>
#include <cstring>

namespace {
std::atomic_bool enabled{false};
void Save(FILE* f) { std::fprintf(f, "world_tank_rock_path=%d\n", TankRockPathEnabled() ? 1 : 0); }
void Read(const char* key, const char* value) {
	int v = 0;
	if (std::strcmp(key, "world_tank_rock_path") == 0 && std::sscanf(value, "%d", &v) == 1)
		TankRockPathSetEnabled(v != 0);
}
void Reset() { TankRockPathSetEnabled(false); }
struct Register {
	Register() { SkeetoSettingsRegister({"tank_rock_path", Save, Read, Reset}); }
} registration;
}

bool TankRockPathEnabled() { return enabled.load(std::memory_order_relaxed); }
void TankRockPathSetEnabled(bool value) { enabled.store(value, std::memory_order_relaxed); }
