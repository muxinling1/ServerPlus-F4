#pragma once
#include <algorithm>
// L4D2 public/matchmaking and tier1/KeyValues.h. Read only, on the engine main thread.
namespace ServerPlus { namespace GroupLevel {
struct KV {
    int symbol;
    const char* text;
    const wchar_t* wide;
    int number;
    unsigned char type,flags[3];
    void* system;
    bool owns;
    KV *next,*child,*chain;
    void* expression;
};
static_assert(offsetof(KV,child)==32 && sizeof(KV)==44,"x86 KeyValues");
struct Symbols {
    virtual ~Symbols()=0;
    virtual void reg(int)=0;
    virtual void* alloc(int)=0;
    virtual void release(void*)=0;
    virtual int symbol(const char*,bool)=0;
};
struct Server {
    virtual unsigned long long id()=0;
    virtual KV* details()=0;
};
struct Manager {
    virtual void enable(bool)=0;
    virtual int count()=0;
    virtual Server* at(int)=0;
};
struct System {
    virtual void* players()=0;
    virtual void* voice()=0;
    virtual Manager* groups()=0;
};
struct Framework {
    virtual bool connect(void*)=0;
    virtual void disconnect()=0;
    virtual void* query(const char*)=0;
    virtual int init()=0;
    virtual void shutdown()=0;
    virtual void frame()=0;
    virtual void* extensions()=0;
    virtual void* events()=0;
    virtual void* title()=0;
    virtual void* session()=0;
    virtual void* messages()=0;
    virtual System* system()=0;
};
inline KV* find(KV* root,int key){
    if(!root||key<0)return nullptr;
    int budget=128;
    for(auto k=root->child;k && budget-->0;k=k->next)
        if(k->symbol==key)return k;
    return nullptr;
}
inline const char* value(KV* k){return k && k->type==1?k->text:nullptr;}
inline int level(const char* s){
    if(!s)return 0;
    const char* levels[]={"Easy","Normal","Hard","Impossible"};
    for(int i=0;i<4;i++)if(!_strnicmp(s,levels[i],16))return i+1;
    return 0;
}
inline int modeCode(const char* s){
    if(!s)return 0;
    const char* modes[]={"coop","versus","realism","survival","scavenge","mutation12"};
    for(int i=0;i<6;i++)if(!_strnicmp(s,modes[i],24))return i+1;
    if(!_strnicmp(s,"campaign",24))return 1;
    if(!_strnicmp(s,"mutation",8) && s[8])return 7;
    return 0;
}
struct Result {
    int mode=0,difficulty=0;
    bool conflict=false;
    void add(int tag,const char* modeText,const char* difficultyText){
        int m=modeText && *modeText?modeCode(modeText):tag;
        if(!m || (tag && tag!=m))return;
        if(mode && mode!=m){conflict=true;return;}
        mode=m;
        if(m!=1 && m!=3)return;
        int n=level(difficultyText);
        if(!n)return;
        if(difficulty && difficulty!=n){conflict=true;return;}
        difficulty=n;
    }
    bool valid() const {return !conflict && mode!=0;}
};
inline bool matches(const char* expected,const char* address){
    return address && !strncmp(expected,address,32);
}
inline Endpoint parseEndpoint(const char* address){
    unsigned a,b,c,d,p;char trailing;
    if(!address || sscanf_s(address,"%3u.%3u.%3u.%3u:%5u%c",&a,&b,&c,&d,&p,&trailing,1u)!=5 ||
       a>255||b>255||c>255||d>255||!p||p>65535)return 0;
    unsigned ip=(a<<24)|(b<<16)|(c<<8)|d;
    return ip?(Endpoint(ip)<<16)|p:0;
}
inline Result lookup(Manager* mgr,Symbols* keys,const Row& row){
    Result onlineResult,localResult,connectResult;
    if(!row.live || !row.ip || !row.port || (row.mode && row.mode!=1 && row.mode!=3))return {};
    int count=mgr->count();
    if(count<=0 || count>4096)return {};
    char expected[32];
    sprintf_s(expected,"%u.%u.%u.%u:%u",row.ip>>24,(row.ip>>16)&255,(row.ip>>8)&255,row.ip&255,unsigned(row.port));
    const int game=keys->symbol("Game",false),diff=keys->symbol("difficulty",false),mode=keys->symbol("mode",false);
    const int server=keys->symbol("Server",false),online=keys->symbol("adronline",false),local=keys->symbol("adrlocal",false);
    int connect=keys->symbol("connectstring",false);
    bool onlineFound=false,connectFound=false;
    for(int i=0;i<count;i++){
        auto item=mgr->at(i);if(!item)continue;
        auto data=item->details(),sv=find(data,server);
        bool direct=matches(expected,value(find(sv,online)));
        bool alternate=matches(expected,value(find(sv,connect)));
        if(!direct && !alternate && !matches(expected,value(find(sv,local))))continue;
        onlineFound|=direct;
        auto g=find(data,game);
        auto& result=direct?onlineResult:alternate?connectResult:localResult;
        connectFound|=alternate;
        result.add(row.mode,value(find(g,mode)),value(find(g,diff)));
    }
    return onlineFound?onlineResult:connectFound?connectResult:localResult;
}
inline bool interfaces(Manager*& mgr,Symbols*& keys){
    auto main=(bool(__cdecl*)())GetProcAddress(GetModuleHandleW(L"tier0.dll"),"ThreadInMainThread");
    if(!main || !main())return {};
    auto factory=(Framework*(__cdecl*)(const char*,int*))GetProcAddress(GetModuleHandleW(L"matchmaking.dll"),"CreateInterface");
    auto symbols=(Symbols*(__cdecl*)())GetProcAddress(GetModuleHandleW(L"vstdlib.dll"),"KeyValuesSystem");
    if(!factory || !symbols)return {};
    auto fw=factory("MATCHFRAMEWORK_001",nullptr);
    auto system=fw?fw->system():nullptr;
    mgr=system?system->groups():nullptr;
    keys=symbols();
    return mgr && keys;
}
inline bool disabled=false;
inline Result safeRead(const Row& row){
    if(disabled)return {};
    __try{
        Manager* mgr;Symbols* keys;
        if(interfaces(mgr,keys))return lookup(mgr,keys,row);
        return {};
    }__except(EXCEPTION_EXECUTE_HANDLER){disabled=true;return {};}
}

// Index live endpoints. Never call GetGameDetails once per list row.
struct PendingMode {
    char address[32];
    unsigned index;
    int priority,mode;
    bool conflict;
};
template<class Match,class Observe>
inline void collect(Manager* mgr,Symbols* keys,PendingMode* rows,int n,Match match,Observe observe){
    int count=mgr->count();
    if(count<=0 || count>4096)return;
    const int server=keys->symbol("Server",false),game=keys->symbol("Game",false);
    const int addresses[]={keys->symbol("adrlocal",false),keys->symbol("connectstring",false),keys->symbol("adronline",false)};
    for(int i=0;i<count;i++){
        auto item=mgr->at(i);if(!item)continue;
        auto data=item->details(),sv=find(data,server);
        auto g=find(data,game);
        if(!sv){observe(i,nullptr,g,-1);continue;}
        int matched=-1;
        for(int k=2;k>=0;k--){
            auto address=value(find(sv,addresses[k]));
            if(!address || !*address || strnlen_s(address,32)>=32)continue;
            auto p=std::lower_bound(rows,rows+n,address,[](const PendingMode& a,const char* b){return strcmp(a.address,b)<0;});
            if(p==rows+n || strcmp(p->address,address))continue;
            if(matched<0)matched=int(p->index);
            if(k+1<p->priority)continue;
            match(*p,g,k+1);
        }
        observe(i,sv,g,matched);
    }
}
template<class Match>
inline void collect(Manager* mgr,Symbols* keys,PendingMode* rows,int n,Match match){
    collect(mgr,keys,rows,n,match,[](int,KV*,KV*,int){});
}
inline int indexRows(const Sheet& sheet,PendingMode* rows,bool includeKnown){
    int n=0;
    for(unsigned i=0;i<sheet.count && i<1024;i++){
        const Row& r=sheet.rows[i];
        if(!r.live || (r.mode && !includeKnown))continue;
        auto& entry=rows[n++];entry={};entry.index=i;
        sprintf_s(entry.address,"%u.%u.%u.%u:%u",r.ip>>24,(r.ip>>16)&255,(r.ip>>8)&255,r.ip&255,unsigned(r.port));
    }
    std::sort(rows,rows+n,[](const PendingMode& a,const PendingMode& b){return strcmp(a.address,b.address)<0;});
    return n;
}
inline void recordMode(PendingMode& p,KV* game,int priority,int mode){
    int m=modeCode(value(find(game,mode)));
    if(priority>p.priority){p.priority=priority;p.mode=0;p.conflict=false;}
    if(m && p.mode && m!=p.mode)p.conflict=true;
    if(m)p.mode=m;
}
inline bool applyModes(Sheet& sheet,const PendingMode* rows,int n){
    bool changed=false;
    for(int i=0;i<n;i++){
        const auto& p=rows[i];
        if(!sheet.rows[p.index].mode && p.mode && !p.conflict){
            sheet.rows[p.index].mode=static_cast<unsigned char>(p.mode);changed=true;
        }
    }
    return changed;
}
inline bool fillModes(Sheet& sheet,Manager* mgr,Symbols* keys){
    // Called only on the game thread. Do not retain engine pointers across frames.
    static PendingMode rows[1024];
    int n=indexRows(sheet,rows,false);
    if(!n)return false;
    const int mode=keys->symbol("mode",false);
    collect(mgr,keys,rows,n,[mode](PendingMode& p,KV* game,int priority){
        recordMode(p,game,priority,mode);
    });
    return applyModes(sheet,rows,n);
}
inline bool supplement(Sheet& sheet){
    if(disabled || !sheet.count || sheet.magic==cachedMagic)return false;
    __try{
        Manager* mgr;Symbols* keys;
        return interfaces(mgr,keys) && fillModes(sheet,mgr,keys);
    }__except(EXCEPTION_EXECUTE_HANDLER){disabled=true;return false;}
}
}}
