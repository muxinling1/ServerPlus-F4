#pragma once
// Narrow cross-TU engine / cvar / entity helpers (defs in skeeto_engine_helpers.cpp).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cstdint>
#include <atomic>
#include "bus/skeeto_host.h"

struct RecvTable { void* props; int nProps; void* pad; const char* name; };
struct ClientClass { void* c0; void* c1; const char* name; RecvTable* table; ClientClass* next; int id; };
enum class SfxEmitBus : unsigned { KillFeedback = 0, ClientUx = 1, InterruptFeedback };

extern std::atomic_bool g_run;
extern std::atomic_bool g_ready;
extern DWORD g_paintTid;
extern std::atomic<bool> g_paintInGame;
extern std::atomic<bool> g_paintLoading;
extern std::atomic<int> g_dbgLocalEnt;
extern std::atomic_bool g_listenHost;
extern void* g_cvar;
extern void* g_trace;
extern void* g_entlist;
extern int g_localUserId;
extern DWORD g_lastLocalUidRefreshAt;

void Log(const char* fmt, ...);
void ConEcho(const char* s);
int CmdArgC(const int* cmd);
const char* CmdArg(const int* cmd, int i);
void ClientCmd(const char* cmd);
void EngClientCmd(const char* cmd);
void EngClientCmdUnrestricted(const char* cmd);
int EngLocal();
void EngGetViewAngles(float* pitchYawRoll);
void EngSetViewAngles(const float* pitchYawRoll);
bool EngEmitLocalSfxBus(const char* sample, float vol, SfxEmitBus bus, int pitch = 100);
bool EngEmitLocalSfx(const char* sample, float vol);
int EngEmitLocalSpatialVoice(int entIndex, const char* sample, const float origin[3]);
uintptr_t FindPat(const char* module, const char* pattern);
bool EngTraceLineWorld(const float* start, const float* end, unsigned mask, struct TraceResultPod* out);
bool EngTraceLineSkip2(const float* start, const float* end, unsigned mask,
	void* skip0, void* skip1, struct TraceResultPod* out);
bool SkeetoNavTraceLine(const float* from, const float* to, unsigned mask, void* skip, void* out,
	unsigned outBytes);
bool SkeetoFeaturesOn();
bool IfaceAlive(void* inst);
bool ListenDetectHost();
void RefreshLocalUserId();
bool EngGameUiVisible();
float EngClientCurTime();
bool EngPlayerInfo(int ent, PlayerInfo* out);

void* EntGet(int i);
bool EntReadable(void* e);
int HudReadEntityIntOr(void* entity, int offset, int fallback);
ClientClass* EntClientClass(int i);
bool EntNetDormant(int index);
const char* EntNetClassName(int i);
uint8_t* FindRecvProp(RecvTable* table, const char* propName);
int FindOffset(RecvTable* table, const char* propName);

int ConVarReadIntBounded(void* var, int lo, int hi);
void* CvarFind(const char* name);
// Exact bounded readbacks for user-initiated operations, not hot paths.
// Only ordinary local variables with the verified native setter may be written.
constexpr size_t kCvarNativeTextCapacity = 256;
enum class CvarTextResult { Unavailable, Restricted, Applied };
struct CvarValueSnapshot {
	char text[kCvarNativeTextCapacity];
	float number;
	int integer;
};
bool CvarReadValueSnapshot(void* var, CvarValueSnapshot& snapshot);
bool CvarMatchesNumericSnapshot(void* var, const CvarValueSnapshot& snapshot);
// Applied means both the original text and the numeric fields were verified.
CvarTextResult CvarRestoreNativeClientValue(void* var, const CvarValueSnapshot& baseline);
bool CvarReadNativeText(void* var, char* out, size_t cap);
bool CvarCanSetNativeClientText(void* var);
CvarTextResult CvarSetNativeClientText(void* var, const char* value, char* actual, size_t cap);
const char* ReadMpGamemode();
void* FindCvarVar(const char* name);
void* CvarParent(void* var);
int CvarFlagsOf(void* var);
void CvarWriteFlags(void* var, int flags);
bool CvarPokePair(void* var, int n, float f);
bool CvarPokeFloatValue(void* var, float v);
bool ListenAddrIsLoopback(const char* a);
bool ListenPtrLooksObject(void* inst);
int CvarGetIntRange(const char* name, int lo, int hi, int fallback);
void CvarSetInt(const char* name, int value);
void CvarSetFloatValue(const char* name, float value);
bool CvarReadPair(void* var, int* nOut, float* fOut);
bool CvarWriteValue(const char* name, const char* value);
bool UnlockConCommand(const char* name, int clearFlags, int setFlags);
void UnlockOverlayCommand();

int CountPat(const char* module, const char* pattern, uintptr_t* out, int maxOut);
bool IsCommonInfectedClass(const char* name);
bool IsWitchClass(const char* name);
void AngleVectors(float pitch, float yaw, float* forward);
unsigned SiDamageEpoch();
unsigned SiDamageGeneration(int ent);
bool LocalPlayEntIsDead(void* ent);
bool LocalPlayOptsWanted();
void LocalPlayResolveClientProps();
using StaggerActivityFn = int(__thiscall*)(void*, int);
extern StaggerActivityFn g_staggerActivityFn;
void StaggerHudResolveActivityFn();
void SkeetoOnLocalShotReverb();

// Trace line; POD ABI in skeeto_trace_types.h.
struct TraceResultPod;
bool EngTraceLine(const float* start, const float* end, unsigned mask, void* skip, TraceResultPod* out);

// Shared by SilentSi warning + TongueCut (defs in skeeto_silent_si.cpp).
bool SilentSiPlayerSpanReadable(void* entity);
void SilentSiDrawWarningIcon(int zc, bool proximity, int cx, int cy, int scale, int alpha,
	COLORREF colorOverride = CLR_INVALID);

void* EngNetChanFromClient();
float NetGraphHudChanFloat(void* nc, int slot, int flow, float lo, float hi);
float NetGraphHudLerpMsFrom(void* interpVar, void* ratioVar, void* rateVar);
const char* EngLookupBinding(const char* binding);
const char* WeaponEntModelNameDirect(int wepIdx);

// Shared UI-worker wake (defs in client_runtime).
extern HANDLE g_clientUiStopEvent;
extern std::atomic<unsigned> g_clientUiWaitFaults;
bool ClientUiNextMessage(MSG* msg, const std::atomic_bool& running);
