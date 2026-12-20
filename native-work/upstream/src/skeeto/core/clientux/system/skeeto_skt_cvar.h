#pragma once
#include <Windows.h>
#include <atomic>

struct SktCvarSlot;
constexpr int kSktCvarMax = 64;

extern int g_sktCvarN;
extern bool g_sktCvarPinsLoaded;
extern DWORD g_sktCvarSaveAt;

void SktCvarEnsureLoaded();
void SktCvarClearPins();
void SktCvarWritePinJob();
int SktCvarMenuWrite(const char* name, float value);
void SkCmd_Cvar(int* cmd);

void SktCvarSuspendLive();
void SktCvarResumeLive();
void SktCvarReapplyOnMapEnter();
void SktCvarFlushPins(bool force);

void MenuShellLanguagePublish();
void UiLanguagePump();
const char* SktCvarReadCString(void* var);
