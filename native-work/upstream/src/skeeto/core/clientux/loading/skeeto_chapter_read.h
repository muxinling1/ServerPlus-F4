#pragma once
#include "bus/helpers/skeeto_memread.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

// Optional file-cache hint for a local campaign. Nothing in this module
// supplies data to the resolver. A wrong prediction only wastes bounded I/O.
namespace skchapter {
inline bool Chapter(const char* s,unsigned& campaign,unsigned& chapter) {
    if(!s || *s++!='c')return false;
    campaign=chapter=0;
    while(*s>='0' && *s<='9' && campaign<100)campaign=campaign*10+*s++-'0';
    if(!campaign || campaign>14 || *s++!='m')return false;
    while(*s>='0' && *s<='9' && chapter<10)chapter=chapter*10+*s++-'0';
    if(!chapter || chapter>9 || *s++!='_' || !*s)return false;
    for(;*s;++s)if(!((*s>='a'&&*s<='z')||(*s>='0'&&*s<='9')||*s=='_'))return false;
    return true;
}
inline const char* Value(const char* entity,const char* key) {
    auto p=std::strstr(entity,key);
    if(!p)return nullptr;
    p+=std::strlen(key);
    while(*p==' ' || *p=='\t')++p;
    return *p=='"' ? p+1 : nullptr;
}
inline bool Destination(const char* current,char* entities,char (&next)[80]) {
    unsigned campaign,chapter;
    if(!Chapter(current,campaign,chapter))return false;
    next[0]=0;
    for(char* p=entities;(p=std::strstr(p,"\"info_changelevel\""))!=nullptr;++p) {
        char* start=p;
        while(start>entities && *start!='{' && *start!='}')--start;
        auto end=std::strchr(p,'}');
        if(!end || *start!='{')return false;
        *end=0;
        const auto flags=Value(start,"\"spawnflags\"");
        const auto name=Value(start,"\"map\"");
        const bool forward=Value(start,"\"classname\"")==p+1 && (!flags || (flags[0]=='0' && flags[1]=='"'));
        if(forward && name) {
            auto quote=std::strchr(name,'"');
            if(!quote || quote-name>=80)return false;
            char target[80]{};
            std::memcpy(target,name,quote-name);
            unsigned c,m;
            if(!Chapter(target,c,m) || c!=campaign || m!=chapter+1 || (next[0] && std::strcmp(next,target)))return false;
            std::memcpy(next,target,sizeof(target));
        }
        p=end;
    }
    return next[0]!=0;
}

struct Reader {
    std::atomic<unsigned> generation{1},pending{0},lastBytes{0},jobs{0};
    std::atomic_bool busy{false};
    unsigned prepared=0;
    char path[MAX_PATH]{};
    struct Job {
        Reader* owner;
        HMODULE module;
        unsigned ticket;
        DWORD start;
        char file[MAX_PATH];
    };
    void Cancel() {
        generation.fetch_add(1);
        pending.store(0);
    }
    // Called once with the live LevelInit arguments, never from Event or Paint.
    void Prepare(const char* current,const char* entities,const char* folder) {
        Cancel();
        prepared=0;
        char map[80]{},next[80]{};
        unsigned c,m;
        if(!folder || !*folder || !skmem::CopyCStr(map,sizeof(map),current) || !Chapter(map,c,m))return;
        constexpr size_t limit=2*1024*1024;
        std::unique_ptr<char[]> text(new(std::nothrow) char[limit]);
        if(!text || !skmem::CopyCStr(text.get(),limit,entities) || !Destination(map,text.get(),next))return;
        const int length=std::snprintf(path,sizeof(path),"%s\\maps\\%s.bsp",folder,next);
        if(length>0 && length<int(sizeof(path)))prepared=generation.load();
    }
    // File worker only. Use buffered reads to populate the OS cache. Never
    // allocate a whole map, wait for the game, or touch an engine interface.
    static unsigned Read(Job& job) {
        auto current=[&](){return job.ticket==job.owner->generation.load() && GetTickCount()-job.start<1500u;};
        if(!current())return 0;
        HANDLE h=CreateFileA(job.file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)return 0;
        constexpr unsigned chunk=128*1024,cap=24*1024*1024;
        unsigned total=0;
        std::unique_ptr<unsigned char[]> buffer(new(std::nothrow) unsigned char[chunk]);
        while(buffer && current() && total<cap) {
            DWORD n=0;
            if(!ReadFile(h,buffer.get(),chunk,&n,nullptr) || !n)break;
            if(!total && (n<8 || std::memcmp(buffer.get(),"VBSP",4)))break;
            total+=n;
            if(n<chunk)break;
        }
        CloseHandle(h);
        return total;
    }
    static void CALLBACK Work(PTP_CALLBACK_INSTANCE instance,void* data) {
        std::unique_ptr<Job> job(static_cast<Job*>(data));
        FreeLibraryWhenCallbackReturns(instance,job->module);
        const bool background=SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_BEGIN)!=FALSE;
        job->owner->lastBytes.store(Read(*job));
        if(background)SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_END);
        job->owner->busy.store(false);
    }
    // Only the owner Paint consumes a transition request. Shutdown and
    // disable invalidate queued work without waiting for a disk request.
    void Submit() {
        const auto ticket=pending.exchange(0);
        if(!ticket || ticket!=prepared || ticket!=generation.load() || busy.exchange(true))return;
        prepared=0;
        std::unique_ptr<Job> job(new(std::nothrow) Job{this,nullptr,ticket,GetTickCount(),{}});
        if(job && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCSTR>(&Work),&job->module)) {
            std::memcpy(job->file,path,sizeof(path));
            auto* submitted=job.release();
            if(TrySubmitThreadpoolCallback(Work,submitted,nullptr)){++jobs;return;}
            job.reset(submitted);
            FreeLibrary(job->module);
        }
        busy.store(false);
    }
};
inline Reader reader;
}
