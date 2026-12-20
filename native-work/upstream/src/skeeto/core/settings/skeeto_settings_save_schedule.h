#pragma once

#include <cstdint>

// Absolute GetTickCount deadline; the latest request replaces any earlier one.
// Scheduling never writes the file. Existing Paint pumps consume a due request
// before attempting the synchronous save.
void RequestDeferredSettingsSave(std::uint32_t deadline);
bool ConsumeDeferredSettingsSaveIfDue();
