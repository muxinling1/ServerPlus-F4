#pragma once

#include <cstdio>

struct ViewModelSettings {
	bool enabled = false;
	bool mirrorEnabled = false;
	bool mirrorPerModel = false;
	float moveStep = .1f;
	float angleStep = 1.f;

	void AdjustStep(bool angle, int direction, bool fine);
	void CycleStep(bool angle);
};

extern ViewModelSettings g_viewModelSettings;

void ViewModelSettingsResetDefaults();
bool ViewModelLoadSetting(const char* line);
void ViewModelSaveSettings(FILE* f);
