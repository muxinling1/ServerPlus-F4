#pragma once
#include <Windows.h>
#include <cstdint>
extern HMODULE g_self;
extern bool g_optClientHideBackItems;
extern bool g_clientAddonHooked;
extern bool g_clientAddonFailed;
extern uint32_t g_clientAddonCalls;
extern uint32_t g_clientAddonFiltered;
#include <atomic>
extern std::atomic_uint32_t g_clientAddonWrongThread;
void ConEcho(const char* s);
void Log(const char* fmt, ...);
void ViewModelFormatProcessStats(char* out, int cap);
void ViewModelFormatMirrorStats(char* out, int cap);
void ViewModelFormatScaleStats(char* out, int cap);
