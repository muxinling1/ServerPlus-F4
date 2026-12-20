#pragma once

#include <atomic>

bool HandleLookupUsable();
extern std::atomic<unsigned> g_campaignMapEpoch;
extern std::atomic_bool g_campaignRoundReset;
void AlarmCarGlowClear(bool restore);