#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstddef>
#include <cwchar>
#include <cstring>
#include <atomic>
#include "SnapshotPath.h"
#include "NativeFavorites.h"
#include "NativePreview.h"
#pragma comment(lib,"crypt32.lib")

namespace ServerPlus {
struct Row {
    wchar_t name[96], map[96], players[16], ping[16];
    unsigned ip;
    unsigned short port;
    unsigned char live,misses;
    wchar_t raw[48];
    unsigned char mode,password;
    unsigned short bots;
};
struct Sheet {
    unsigned magic, count;
    wchar_t stamp[32];
    Row rows[1024];
};
static_assert(sizeof(Row)==556 && offsetof(Sheet,rows)==72,"snapshot layout");
inline SRWLOCK sheetLock=SRWLOCK_INIT;
inline Sheet published{};
inline std::atomic<unsigned> revision{0};

template<size_t N> inline bool clean(const wchar_t (&field)[N]) {
    for(auto c:field){if(!c)return true;if(c<32 || c==127)return false;}
    return false;
}
constexpr unsigned cachedMagic=0x43505353;
inline bool accept(const BYTE* bytes,size_t length,bool cached=false){
    if(length<72 || length>sizeof(Sheet))return false;
    unsigned header[2];memcpy(header,bytes,8);
    if(header[0]!=(cached?cachedMagic:0x44505353) || !header[1] || header[1]>1024 || length!=72+header[1]*sizeof(Row))return false;
    static Sheet incoming{}; // only the service worker writes here
    memcpy(&incoming,bytes,length);
    if(!clean(incoming.stamp))return false;
    for(unsigned i=0;i<incoming.count;i++){
        const Row& r=incoming.rows[i];
        if(cached && (r.live || r.misses || r.mode || r.bots || r.password || *r.players || *r.ping))return false;
        if(r.mode>7 || r.password>1)return false;
        if(!clean(r.name)||!clean(r.map)||!clean(r.raw)||!clean(r.players)||!clean(r.ping)||!r.ip||!r.port||r.live>1 || r.misses>3 || (r.live && r.misses))return false;
    }
    for(unsigned i=0;i<incoming.count;i++)
        for(auto& ch:incoming.rows[i].map){if(!ch)break;if(ch==L'·')ch=L'-';}
    // Maintain the order of matching endpoints even after the helper restarts.
    // Only this worker writes published. Do the comparison outside the paint lock.
    static Sheet sorted{};
    memcpy(&sorted,&incoming,72);sorted.count=0;
    bool used[1024]{};
    for(unsigned i=0;i<published.count;i++){
        auto& old=published.rows[i];
        for(unsigned j=0;j<incoming.count;j++){
            auto& next=incoming.rows[j];
            if(!used[j] && old.ip==next.ip && old.port==next.port){
                sorted.rows[sorted.count++]=next;used[j]=true;break;
            }
        }
    }
    for(unsigned j=0;j<incoming.count;j++)if(!used[j])sorted.rows[sorted.count++]=incoming.rows[j];
    AcquireSRWLockExclusive(&sheetLock);
    memcpy(&published,&sorted,length);++revision;
    ReleaseSRWLockExclusive(&sheetLock);
    return true;
}
inline bool readSnapshot(bool cached=false){
    // Called only from Skeeto's file worker. Keep the last good copy on errors.
    FILE* f=nullptr;
    if(_wfopen_s(&f,serverPlusFile,L"rb") || !f)return false;
    static BYTE buffer[sizeof(Sheet)+8192];
    size_t n=fread(buffer,1,sizeof(buffer),f);
    bool complete=feof(f)!=0;fclose(f);
    if(!complete || !n)return false;
    DATA_BLOB input{static_cast<DWORD>(n),buffer},output{};
    if(!CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output))return false;
    bool ok=accept(output.pbData,output.cbData,cached);
    LocalFree(output.pbData);
    return ok;
}
inline bool takeSnapshot(Sheet& data,unsigned& seen){
    if(!TryAcquireSRWLockShared(&sheetLock))return false;
    bool changed=seen!=revision;
    if(changed){
        memcpy(&data,&published,72+published.count*sizeof(Row));
        seen=revision;
    }
    ReleaseSRWLockShared(&sheetLock);
    return changed;
}

// The game UI only publishes a request. File and process operations run in the service worker.
enum Phase { Idle, Queued, Updating, Ready, Failed };
inline std::atomic<int> phase{Idle},command{0},errorCode{0};
inline std::atomic<DWORD> completed{0};
inline bool request(bool full){
    int old=phase.load();
    if(old==Queued || old==Updating || !phase.compare_exchange_strong(old,Queued))return false;
    command.store(full?2:1);return true;
}
inline bool busy(){return phase==Queued || phase==Updating;}
struct RefreshSetting {
    std::atomic<int> seconds{-1};
    std::atomic<bool> failed{false};
    int saved=-1;
    void pump(const wchar_t* path){
        if(saved<0){
            FILE* f=nullptr;int value=0;
            if(!_wfopen_s(&f,path,L"rb")){
                char buf[12]{};
                size_t n=fread(buf,1,11,f);fclose(f);
                if(n==2 && (!strcmp(buf,"30") || !strcmp(buf,"60")))value=atoi(buf);
            }
            saved=value;int unset=-1;seconds.compare_exchange_strong(unset,value);
        }
        int value=seconds.load();
        if(value==saved)return;
        wchar_t tmp[1024];swprintf_s(tmp,L"%s.tmp",path);
        FILE* f=nullptr;bool ok=false;
        if(!_wfopen_s(&f,tmp,L"wb")){
            int n=fprintf(f,"%d",value);
            ok=fclose(f)==0 && n>0 && MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
        }
        failed=!ok;saved=value;
    }
};
inline RefreshSetting setting;
#ifdef SERVER_PLUS_TEST
constexpr const wchar_t* intervalFile=L"interval-test.cfg";
#else
inline const wchar_t* const intervalFile=serverPlusInterval;
#endif
struct Bridge {
    HANDLE process=nullptr,events[5]{};
    std::atomic<bool> running{false};
    DWORD started=0;
    bool init(){
        const wchar_t* labels[]={L"state",L"full",L"done",L"stop",L"cached"};
        for(int i=0;i<5;++i)if(!events[i]){
            wchar_t key[128];swprintf_s(key,L"Local\\ServerPlus13.%lu.%s",GetCurrentProcessId(),labels[i]);
            events[i]=CreateEventW(nullptr,FALSE,FALSE,key);
            if(!events[i])return false;
        }
        return true;
    }
    void stop(){
        running=false;
        if(initServerPlusPaths()){
            setting.pump(intervalFile);
            favorites.pump();
        }
        preview.stop();
        if(events[3])SetEvent(events[3]);
        if(process){CloseHandle(process);process=nullptr;}
        for(auto& e:events)if(e){CloseHandle(e);e=nullptr;}
    }
    bool start(int cmd){
        preview.start();
        if(!init())return false;
        if(process && WaitForSingleObject(process,0)==WAIT_OBJECT_0){CloseHandle(process);process=nullptr;}
        ResetEvent(events[2]);
        if(process)return SetEvent(events[cmd-1])!=0;
        for(auto e:events)ResetEvent(e);
        wchar_t args[1200];
        swprintf_s(args,L"\"%s\" --live %lu",serverPlusHelper,GetCurrentProcessId());
        STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
        if(!CreateProcessW(serverPlusHelper,args,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,serverPlusGame,&si,&pi))return false;
        CloseHandle(pi.hThread);process=pi.hProcess;running=true;return true;
    }
    void finish(int code){
        errorCode=code;completed=GetTickCount();phase=code?Failed:Ready;
    }
    void pump(){
        if(!initServerPlusPaths()){
            if(command.exchange(0))finish(16);
            return;
        }
        setting.pump(intervalFile);
        favorites.pump();
        if(process && WaitForSingleObject(process,0)==WAIT_OBJECT_0)running=false;
        int cmd=command.exchange(0);
        if(cmd){
            started=GetTickCount();phase=Updating;
            if(!start(cmd)){finish(16);return;}
        }
        if(phase!=Updating || !process)return;
        if(WaitForSingleObject(events[2],0)==WAIT_OBJECT_0){finish(readSnapshot()?0:17);return;}
        if(WaitForSingleObject(events[4],0)==WAIT_OBJECT_0 && !revision)readSnapshot(true);
        DWORD code=0;
        if(!GetExitCodeProcess(process,&code) || code!=STILL_ACTIVE){
            CloseHandle(process);process=nullptr;finish(code?int(code):18);
        }else if(GetTickCount()-started>40000){SetEvent(events[3]);finish(19);}
    }
};
inline Bridge bridge;
}
