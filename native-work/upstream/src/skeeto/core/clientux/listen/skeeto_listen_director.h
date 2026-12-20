#pragma once
#include <Windows.h>

const wchar_t* DirectorTempoName(int tempo);
COLORREF DirectorTempoColor(int tempo);
void ListenDirectorPanelPaint();
bool ListenLiveCommonCount(int& count); // Paint thread; listen host only
bool ListenCampaignFlowPercent(int* percent);
void LocalDirectorNudgeScreen(int dx, int dy);
