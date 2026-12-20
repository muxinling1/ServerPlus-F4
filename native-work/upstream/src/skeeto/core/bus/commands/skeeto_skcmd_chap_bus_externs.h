#pragma once

void ConEcho(const char* s);
void ChapStatsBeginHold();
void ChapStatsEndHold();
bool ChapStatsScoreLoad();
bool EngInGame();
extern void* g_engine;
#include "settings/skeeto_chapstats_settings.h"
