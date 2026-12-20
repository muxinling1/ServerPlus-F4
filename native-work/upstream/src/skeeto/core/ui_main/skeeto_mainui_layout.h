#pragma once

#include "ui_main/skeeto_mainui_layout_types.h"

struct MainUiAppliedLayout {
	MainUiLayoutSlot slots[kMainUiLayoutMax]{};
	int count = 0;
	bool hideDecor = false;
};

// Initialized before Paint starts, then modified only on the Paint thread.
extern MainUiAppliedLayout g_mainUiAppliedLayout;

struct MainUiConfigValues {int enabled,accent,backdrop,mode,difficulty,recent,query,battles;int backdropFollow=0,backdropRgb=0;int limit=256;int hints=1,version=1,gameName=1,textAutoScale=1,logo=1,accentLine=1,fixedShortcuts=1;};

bool MainUiActionKnown(int action);
bool MainUiLayoutHasNavigationHint();
void MainUiLayoutReset();
bool MainUiConfigWriteProfile(char* body, const MainUiConfigValues& values);
bool MainUiConfigReadProfile(const char* body, MainUiConfigValues& values);
