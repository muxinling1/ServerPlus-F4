#pragma once
// No-corpse / dissolve / force-cvar / director / viewroll — true TU
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
void ClientUxPaintNoCorpse();
void ClientUxNoCorpseDestroyPump();
void ClientUxApplyNoCorpseCvars(bool force);
void ClientUxApplyForceCvars(bool force);
void ClientUxApplyDirectorHud(bool force);
void ClientUxApplyViewRoll(bool force);
void ClientUxViewRollPump();
void ClientUxDissolvePump();
void ClientUxDissolveRagCleanPump();
void ClientUxDissolveDrop();
void ClientUxDissolveShutdown(bool restoreTargets);
void ClientUxDissolveOnPlayerSpawn(void* ev);
void ClientUxOnZombieDeath(void* ev);
bool ClientUxDissolveBackendFailed();
void ClientUxClearNoCorpseTracks();
void ClientUxReleaseNoCorpseTracks();
void ClientUxDropNoCorpseKind(bool si);
void ClientUxTrackCorpse(int ent, DWORD holdMs, bool si);
bool ClientUxIsPlayerPawnClass(const char* name);
bool DissSiWanted();
bool DissCiWanted();
bool DissAnyWanted();
void NoCorpseSettingsResetDefaults();
void NoCorpseSettingsLoadBegin();
bool NoCorpseHadDissolveCiKey();
void DissCiHurtNote(int ent, void* ptr);
void ClientPerfPump();
