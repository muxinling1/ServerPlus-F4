#pragma once

#include <Windows.h>

void MainUiBeforePaint(int mode);
void MainUiPrepareLayer();
void MainUiPaintUnderlay();
void MainUiPaintStartup(int mode);
void MainUiAfterPaint(int mode);

void MainUiGate(const char* reason);
bool MainUiHomeMatches();
bool MainUiEnsureFonts();