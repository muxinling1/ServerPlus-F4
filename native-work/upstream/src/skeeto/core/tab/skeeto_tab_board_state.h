#pragma once

#include "tab/skeeto_panel_draw.h"

struct TabBoardDisplaySettings {
	int scale;
	bool resolutionScale;
	bool showSpecialStatus;
	int maxRows;
	PanelStyle style;
};

TabBoardDisplaySettings& TabBoardDisplay();
const PanelStyle& TabBoardDefaultStyle();
void TabBoardResetSettings();
bool TabBoardLoadSetting(const char* line);
void TabBoardSaveSettings(FILE* file);

// The event and Paint callers resolve player identity before updating the ledger.
void TabBoardRecordKill(int creditedUserId, int kind);
void TabBoardUndoCommonKill(int creditedUserId);
void TabBoardKillsFor(int userId, int* common, int* special, int* survivors);
void TabBoardSampleCheckpointKills(int userId, int common, int special);
void TabBoardResetCheckpointKills(bool subtractBase);
void TabBoardKillsClear();
