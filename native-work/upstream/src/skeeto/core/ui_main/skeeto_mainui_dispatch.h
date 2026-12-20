#pragma once

#include <Windows.h>

void MainUiSetEnabled(bool enabled);
void MainUiUseNative();
void MainUiConsumeExpertPending();
void MainUiQuickTestLoadoutLevelInit(const char* mapName);
void MainUiQuickTestLoadoutPump();
void MainUiPollInputBridge();
void MainUiSelectPanel(int panel);
