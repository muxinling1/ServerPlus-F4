#pragma once
#include <Windows.h>
#include <atomic>

void Log(const char* fmt, ...);
void SkeetoGameRoot(char* out, size_t n);
extern bool g_optKbListSection;
extern std::atomic_bool g_paintLoading;
extern std::atomic_bool g_uiEnglish;
