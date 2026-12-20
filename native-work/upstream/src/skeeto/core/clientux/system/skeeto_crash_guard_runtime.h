#pragma once
void CrashGuardGamePump();
void CacheOffloadGamePump();
void CrashGuardRestoreIndexEntry();
void CrashGuardBootstrap();
void CrashGuardMenuFormatState(int state, bool protectionWarning, wchar_t* output, size_t capacity);
bool LocalListenMenuTeleportBug();
void LocalListenMenuPickCharacter(int digit);
void LocalListenMenuSetCharChange(bool enabled);
const char* ParrySoundMenuDisplayName();
const wchar_t* CacheOffloadMenuStateName(int status);
void SkCmd_CacheStatus(int* userData);
void SkCmd_CacheReclaim(int* userData);
void SkCmd_CrashGuardStatus(int* userData);
