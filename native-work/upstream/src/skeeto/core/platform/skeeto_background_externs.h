#pragma once

#include "platform/skeeto_background.h"

extern bool g_optBackgroundEngine;
extern bool g_optBackgroundRandomStart;
extern int g_optBackgroundMp4Advance;
extern char g_backgroundId[64];
extern int g_backgroundFit;
extern int g_backgroundVolume;
extern bool g_backgroundUsingBik;
extern int g_backgroundLastBackend;

const wchar_t* BackgroundFitNameW(int fit);
void BackgroundCurrentNameW(wchar_t* out, int cap);