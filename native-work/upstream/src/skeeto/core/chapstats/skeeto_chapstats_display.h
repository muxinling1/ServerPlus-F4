#pragma once

#include <Windows.h>

// Host dispatches paired key commands, resets and Paint on their existing paths.
void ChapStatsBeginHold();
void ChapStatsEndHold();
bool ChapStatsHeld();
DWORD ChapStatsHoldStartedAt();
bool ChapStatsTakeRosterRefresh(DWORD now);

void ChapStatsResetPage();
void ChapStatsDisplayReset();
DWORD ChapStatsPageMs();
int ChapStatsResolvePage(DWORD elapsed, int pages);
bool ChapStatsManualPage();
