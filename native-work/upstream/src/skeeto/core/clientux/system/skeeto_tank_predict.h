#pragma once
// World HUD: Tank punch / facing / range / look-at — true TU
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
void TankPredictSettingsResetDefaults();
bool WorldTankPredictWanted();
void WorldTankPredictClear();
void WorldTankPredictPaint();
