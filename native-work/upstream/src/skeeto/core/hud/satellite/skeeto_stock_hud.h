#pragma once

#include "platform/skeeto_vgui_panel.h"
#include <cstdio>

struct StockHudOptions {
	bool master;
	bool team;
	bool weapon;
	bool pickup;
	bool progress;
	bool tips;
	bool script;
};

enum class HudHidePart { Team, Weapon, Pickup, Progress, Tips, Core };

const StockHudOptions& HudHideOptions();
void HudHideResetSettings();
void HudHideSettingsLoadBegin();
bool HudHideLoadSetting(const char* line, bool& hadHudHideParts);
void HudHideFinishSettings();
void HudHideSaveSettings(FILE* file);

void HudHideToggle(HudHidePart part);
bool HudHideSetScriptHidden(bool hidden);
void HudHideTick();
void HudHideInvalidate();
bool StockHudSteamAvatarBeforePaint(bool gamePanels);
void StockHudSteamAvatarAfterPaint();

struct StockHudDiagnostics {
	int team, weapon, pickup, script, progress, tips;
	unsigned searches, faults;
	HudVguiBagDiagnostics bags;
};
StockHudDiagnostics HudHideDiagnostics();
