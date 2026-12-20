#pragma once

#include <cstdio>

struct FastLoadSettings {
	bool enabled = false;
	bool pathReuse = false;
	bool vpkSkip = false;
	bool wait = false;
	bool asyncMesh = true;
	bool asyncCollide = true;
	bool asyncAnims = false;
	bool localReady = false;
	bool earlyView = false;
	bool localTransition = false;
	bool lessModelData = false;
	bool lessTouch = false;
	bool lessPreload = false;
	bool mapPacks = false;
	bool fileFilter = false;
	bool lessTextureWarmup = false;
	bool wideDirectories = false;
	bool missSpan = false;
	bool reuseGraphics = false;
	bool keepIndex = false;
	bool readAhead = false;
	bool diag = false;
	bool chatTime = true;
};

// The numbered menu and Paint-side controller share the same option storage.
extern FastLoadSettings g_fastLoadSettings;

void FastLoadResetSettings();
bool FastLoadLoadSetting(const char* line);
void FastLoadSaveSettings(FILE* file);
