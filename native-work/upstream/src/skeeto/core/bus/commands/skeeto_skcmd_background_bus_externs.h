#pragma once
#include <Windows.h>
#include <atomic>

int CmdArgC(const int* cmd);
const char* CmdArg(const int* cmd, int i);
void ConEcho(const char* s);
void SaveSettings();
bool SkeetoFeaturesOn();

void BackgroundApplyConfig();
bool SkeetoBackgroundReload();
bool SkeetoBackgroundNext();
int SkeetoBackgroundCount();
const char* SkeetoBackgroundCurrentId();
const char* SkeetoBackgroundCurrentName();

extern bool g_optBackgroundEngine;
extern char g_backgroundId[64];
extern std::atomic_int g_backgroundPauseRequest;
extern std::atomic_bool g_backgroundCoreInitialized;
extern std::atomic_bool g_backgroundShutdownPending;
