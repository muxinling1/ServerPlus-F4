#pragma once

#include <cstdio>

struct CapHudSettings {
	bool enabled = false;
	int align = 4;
	bool absolute = false;
	int offsetX = 0;
	int offsetY = 72;
	int font = 20;
	int scale = 100;
	int layoutFont = 20;
	// Hunter, Jockey, Smoker, Charger. Zero keeps the per-infected color.
	int colors[4]{};
};

extern CapHudSettings g_capHudSettings;

void CapHudResetPos();
void CapHudResetSettingsForLoad();
void CapHudSettingsLoadBegin();
void CapHudSettingsLoadEnd();
void ClampCapHud();
bool CapHudLoadSetting(const char* line, bool& hadLayoutFont);
void CapHudFinishSettings(bool hadLayoutFont);

// Each group is written in its original position in the settings file.
void CapHudSaveSettings(FILE* f);
void CapHudSaveScale(FILE* f);
void CapHudSaveLayoutFont(FILE* f);
