#pragma once
#include <windows.h>
#include <cwchar>
#include <cstdlib>

// Game root comes from the host EXE. Runtime files are isolated in ServerPlusF4.
inline wchar_t serverPlusGame[1024]{},serverPlusFile[1024]{},serverPlusHelper[1024]{};
inline wchar_t serverPlusStars[1024]{},serverPlusInterval[1024]{};
inline bool ensureServerPlusDirectory(const wchar_t* path){
    if(CreateDirectoryW(path,nullptr))return true;
    if(GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    DWORD flags=GetFileAttributesW(path);
    return flags!=INVALID_FILE_ATTRIBUTES && (flags&FILE_ATTRIBUTE_DIRECTORY);
}
inline bool initServerPlusPaths(){
    static bool ready=false;
    if(ready)return true;
    wchar_t root[1024]{};
    DWORD length=GetModuleFileNameW(nullptr,root,_countof(root));
    if(!length || length>=_countof(root)-70)return false;
    wchar_t* slash=wcsrchr(root,L'\\');
    if(!slash)return false;
    slash[1]=0;
#ifdef SERVER_PLUS_TEST
    DWORD testLength=GetEnvironmentVariableW(L"SERVER_PLUS_F4_TEST_GAME",serverPlusGame,_countof(serverPlusGame));
    if(!testLength || testLength>=_countof(serverPlusGame))return false;
#else
    wcscpy_s(serverPlusGame,root);
#endif
    wchar_t home[1024]{},data[1024]{};
    if(swprintf_s(home,L"%sServerPlusF4",root)<0 || swprintf_s(data,L"%s\\data",home)<0 ||
       swprintf_s(serverPlusHelper,L"%s\\ServerPlusF4Query21.exe",home)<0 ||
       swprintf_s(serverPlusFile,L"%s\\servers-v017.snapshot",data)<0 ||
       swprintf_s(serverPlusStars,L"%s\\favorites.cache",data)<0 ||
       swprintf_s(serverPlusInterval,L"%s\\refresh-seconds.cfg",data)<0)return false;
    ready=ensureServerPlusDirectory(home) && ensureServerPlusDirectory(data);
    return ready;
}
