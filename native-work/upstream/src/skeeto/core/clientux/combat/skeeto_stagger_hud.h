#pragma once
// SI stagger / shove-window world HUD — true TU API.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void StaggerHudSettingsResetDefaults();
void StaggerHudClear();
void StaggerHudPaint();
void StaggerHudOnPlayerShoved(void* ev);
void StaggerHudOnPlayerDeath(void* ev);
bool StaggerHudHasTarget();
void StaggerHudInvalidateFont();
