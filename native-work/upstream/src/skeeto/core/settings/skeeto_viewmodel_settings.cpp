#include "settings/skeeto_viewmodel_settings.h"

#include "settings/skeeto_settings_registry.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

ViewModelSettings g_viewModelSettings;

static constexpr float kMoveSteps[]{.001f, .002f, .01f, .02f, .1f, .5f, 1.f, 5.f};
static constexpr float kAngleSteps[]{.01f, .04f, .1f, .4f, 1.f, 5.f, 15.f};

static float ClampViewModelStep(float value, bool angle) {
	const float minimum = angle ? kAngleSteps[0] : kMoveSteps[0];
	const float maximum = angle ? kAngleSteps[std::size(kAngleSteps) - 1] : kMoveSteps[std::size(kMoveSteps) - 1];
	return std::fmax(minimum, std::fmin(maximum, value));
}

void ViewModelSettings::AdjustStep(bool angle, int direction, bool fine) {
	float& value = angle ? angleStep : moveStep;
	const float unit = angle ? kAngleSteps[0] : kMoveSteps[0];
	value = std::round((value + direction * (fine ? unit : unit * 10)) / unit) * unit;
	value = ClampViewModelStep(value, angle);
}

void ViewModelSettings::CycleStep(bool angle) {
	float& value = angle ? angleStep : moveStep;
	const float* choices = angle ? kAngleSteps : kMoveSteps;
	const auto count = angle ? std::size(kAngleSteps) : std::size(kMoveSteps);
	std::size_t next = 0;
	while (next < count && choices[next] <= value + .000001f) ++next;
	value = choices[next == count ? 0 : next];
}

static void ViewModelSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	auto& s = g_viewModelSettings;
	int v = 0;
	float step = 0.f;
	if (!strcmp(key, "viewmodel_enabled") && sscanf(value, "%d", &v) == 1)
		s.enabled = v != 0;
	else if (!strcmp(key, "viewmodel_mirror") && sscanf(value, "%d", &v) == 1)
		s.mirrorEnabled = v != 0;
	else if (!strcmp(key, "viewmodel_mirror_per_model") && sscanf(value, "%d", &v) == 1)
		s.mirrorPerModel = v != 0;
	else if (!strcmp(key, "viewmodel_move_step") && sscanf(value, "%f", &step) == 1) {
		if (std::isfinite(step)) s.moveStep = ClampViewModelStep(step, false);
	} else if (!strcmp(key, "viewmodel_angle_step") && sscanf(value, "%f", &step) == 1) {
		if (std::isfinite(step)) s.angleStep = ClampViewModelStep(step, true);
	}
}

void ViewModelSettingsResetDefaults() {
	g_viewModelSettings = {};
}

bool ViewModelLoadSetting(const char* line) {
	auto& s = g_viewModelSettings;
	int v = 0;
	float step = 0.f;
	if (sscanf(line, "viewmodel_enabled=%d", &v) == 1) { s.enabled = v != 0; return true; }
	if (sscanf(line, "viewmodel_mirror=%d", &v) == 1) { s.mirrorEnabled = v != 0; return true; }
	if (sscanf(line, "viewmodel_mirror_per_model=%d", &v) == 1) { s.mirrorPerModel = v != 0; return true; }
	if (sscanf(line, "viewmodel_move_step=%f", &step) == 1) {
		if (std::isfinite(step)) s.moveStep = ClampViewModelStep(step, false);
		return true;
	}
	if (sscanf(line, "viewmodel_angle_step=%f", &step) == 1) {
		if (std::isfinite(step)) s.angleStep = ClampViewModelStep(step, true);
		return true;
	}
	return false;
}

void ViewModelSaveSettings(FILE* f) {
	fprintf(f, "viewmodel_enabled=%d\nviewmodel_move_step=%.6g\nviewmodel_angle_step=%.6g\n", g_viewModelSettings.enabled ? 1 : 0, g_viewModelSettings.moveStep, g_viewModelSettings.angleStep);
	fprintf(f, "viewmodel_mirror=%d\nviewmodel_mirror_per_model=%d\n", g_viewModelSettings.mirrorEnabled ? 1 : 0, g_viewModelSettings.mirrorPerModel ? 1 : 0);
}

struct ViewModelSettingsReg {
	ViewModelSettingsReg() {
		SkeetoSettingsRegister({ "viewmodel", &ViewModelSaveSettings, &ViewModelSettingsLoad, &ViewModelSettingsResetDefaults });
	}
};
static ViewModelSettingsReg g_viewModelSettingsReg;
