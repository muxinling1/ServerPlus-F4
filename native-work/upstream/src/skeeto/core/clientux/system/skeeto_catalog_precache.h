#pragma once
#include <Windows.h>
void FeedbackCatalogPump();
void PrecacheSelectedParticles(const char* reason);
const char* NormSoundSample(const char* relativePath);
int NativeAddonsLoadState();
extern bool g_feedbackCatalogRecoveryDone;
extern bool g_feedbackCatalogRecoveryRunning;
extern DWORD g_feedbackCatalogReadAt;
extern int g_feedbackCatalogMountState;
