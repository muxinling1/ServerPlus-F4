#pragma once

void GameEventsLocalPlayOnPlayerSay(void* ev);
void GameEventsLocalPlayOnCharBotSwap(void* ev, bool playerTookBot);
void GameEventsLocalPlayOnRoundBoundary(bool start);
void GameEventsLocalPlayOnWitchSpawn(void* ev);
void GameEventsLocalPlayOnWitchKilled(void* ev);

void LocalPlayPumpCharacterCommand();
void LocalPlayTickCharPersist();
void LocalPlayRestore(const char* why);
void LocalPlaySync(const char* why);
void LocalPlayPrecacheAllSurvivors(const char* why);
void LocalPlaySetCharChangeEnabled(bool enabled, const char* why);
void LocalPlayMenuPickCharacter(int digit);
void LocalPlayQueueCharacter(int character);
int LocalPlayCharacterFromToken(const char* token);
void LocalPlayChangeSurvivor(int prop, const char* model, const wchar_t* name);

extern int g_witchId[8];
extern float g_witchFxPos[8][3];
extern bool g_witchFxPosValid[8];
extern int g_offSurvCharServer;
