#pragma once

#include <Windows.h>

bool MainUiConfigCapture(char* body);
bool MainUiConfigApply(char* body, bool startup = false);
char* MainUiConfigBody();

void MainUiConfigMarkDirty(DWORD saveAt);
void MainUiConfigRequestImmediateSave();
void MainUiConfigStartupLoad();
void MainUiConfigPersistPump();