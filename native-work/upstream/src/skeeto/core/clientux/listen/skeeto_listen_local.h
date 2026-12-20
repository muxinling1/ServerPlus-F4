#pragma once
#include <cstdint>

// Listen-host local option apply (cvars / AFK patches / melee·nofall hooks).
// Settings: skeeto_listen_local_settings.*

void ListenPump();
bool ListenReadWitchHealth(int index, int* health, int* maximum);
int ListenReadPlayerReserveAmmo(int playerIndex, int weaponIndex); // -1 unavailable
void ListenOnLevelInit();
void ListenMarkDirty();

void ListenLocalNotifyServerLevelInit();
void ListenLocalNotifyServerLevelShutdown();

void ListenLocalMeleeScriptTimingPump();
void ListenLocalNoFallSync();

void ListenLocalSettingsResetHooks();

bool ListenLocalOptsWanted();
bool ListenLocalCvarWriteInt(const char* name, int v);
void ListenLocalRestoreNamed(const char* const* names);
void ListenLocalSnapForget(const char* name);

void ListenLocalOnNoFallMenuToggle();
void ListenLocalOnMeleeScriptMenuToggle(bool enabled);
void ListenLocalCsEnsure();
bool AfkWrite(uint8_t* p, const uint8_t* src, int n);

bool ListenAddrIsStrictLoopback(const char* a);
bool ListenAddrIsLoopback(const char* a);
bool ListenPtrLooksObject(void* inst);
int ListenLocalEngineTickGuess();