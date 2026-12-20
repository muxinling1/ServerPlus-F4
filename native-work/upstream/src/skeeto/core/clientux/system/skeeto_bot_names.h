#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

// Menu / clipboard feedback line owned by the bot-names feature.
extern wchar_t g_botNameMenuStatus[128];

void BotNameRuntimePump();
void BotNameRuntimeStop();
void BotNameResetLocalizationCaches();
bool BotNameRefreshUtf8(int role);
bool BotNameAssignUtf8Value(int role, const char* value);
void BotNameResetValue(int role);
bool BotNameApplyClipboard(int role);