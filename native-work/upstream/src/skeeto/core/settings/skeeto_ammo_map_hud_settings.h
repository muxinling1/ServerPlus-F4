#pragma once

#include <cstdio>

void AmmoMapHudSettingsResetDefaults();
void AmmoMapHudSettingsLoadBegin();
bool AmmoMapHudLoadSetting(const char* line);
bool AmmoMapHudSettingsLoadEnd();