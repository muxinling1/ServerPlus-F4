#pragma once

#include <cstdio>

void TeamWorldHudSettingsResetDefaults();
void TeamWorldHudSettingsLoadBegin();
void TeamWorldHudSettingsLoadEnd();
bool TeamWorldHudLoadSetting(const char* line);