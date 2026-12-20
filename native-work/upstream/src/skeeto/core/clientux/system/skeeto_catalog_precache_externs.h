#pragma once
#include "clientux/combat/skeeto_hit_feedback.h"
#include <Windows.h>
#include <atomic>

extern void* g_engine;
extern std::atomic_bool g_run;
extern bool g_menuVisible;
extern bool g_menuParked;
extern int g_menuPage;
extern bool g_feedbackCatalogRecoveryDone;
extern bool g_feedbackCatalogRecoveryRunning;
extern DWORD g_feedbackCatalogReadAt;
extern int g_feedbackCatalogMountState;
extern std::atomic_bool g_paintConnected;
extern std::atomic_bool g_paintInGame;
extern std::atomic_bool g_paintLoading;
extern std::atomic_bool g_mapEnterGameThreadResetPending;
extern char g_gameL4d2Dir[];
extern bool g_optFeedbackWorkshopRecovery;
using PrecacheParticleFn = int(__cdecl*)(const char*);
extern PrecacheParticleFn g_precache;
bool BackgroundPtrInModule(const void* p, HMODULE mod);

bool SkeetoFeaturesOn();
bool DlcEngineGlobTried();
bool DlcStyleLimitPending();
bool DlcEnsureCatalog(const char* root, bool menu);
bool DlcCatalogRecoveryBegin();
int DlcCatalogRecoveryPump();
void DlcCatalogRecoveryCancel();
void DlcAllowEngineGlobAgain();
int DlcOpenSelectedStyleFiles();
bool DlcSelectedStyleMissing();
bool DlcEngineCatalogReady();
void DlcNoteGameSearchPath();
struct DlcCatalog;
const DlcCatalog* DlcGetCatalog();
int DlcLastEngineJsonCount();
int DlcLastReloadMs();
int CountPat(const char* mod, const char* pattern, uintptr_t* out, int maxOut);
void Log(const char* fmt, ...);