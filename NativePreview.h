#pragma once
#include <windows.h>
#include <atomic>
#include <cwchar>
#include <cstring>
#include <cstddef>
namespace ServerPlus {
enum class MapAvailability : ULONG { Unknown, Installed, Missing };
struct PreviewInfo {
    LONG state;
    wchar_t title[96],chapter[80],author[80],source[56],installed[48],url[80];
};
struct GroupIdentity {
    wchar_t campaign[128],title[128];
    int chapter;
};
struct GroupPage {
    wchar_t url[80],version[32];
};
struct GroupHint : GroupIdentity {
    GroupPage page;
};
struct LinkMemory {
    ULONG format;
    GroupPage page;
    wchar_t extra[2][80];
};
constexpr ULONG linkFormat=0x314b4e4c;
struct CatalogLabel { wchar_t raw[48],label[96]; };
struct CatalogMemory {
    volatile LONG request,ack,status,revision,count;
    CatalogLabel rows[1024];
};
struct PreviewMemory {
    volatile LONG request;
    volatile LONG heartbeat;
    wchar_t raw[48];
    volatile LONG ruleRequest,ip,port,ruleReply,mode,difficulty;
    volatile LONG response;
    PreviewInfo info;
    ULONG englishCapacity;
    volatile ULONG availability;
    BYTE rgba[256*128*4];
    wchar_t englishName[128];
    GroupIdentity group;
    CatalogMemory catalog;
    LinkMemory links;
};
static_assert(offsetof(PreviewMemory,response)==128 && offsetof(PreviewMemory,englishCapacity)==1016 &&
    offsetof(PreviewMemory,availability)==1020 &&
    offsetof(PreviewMemory,rgba)==1024 && offsetof(PreviewMemory,englishName)==1024+256*128*4 &&
    offsetof(PreviewMemory,group)==132352 && sizeof(GroupIdentity)==516 &&
    offsetof(PreviewMemory,catalog)==132868 && sizeof(CatalogLabel)==288 &&
    offsetof(PreviewMemory,links)==427800 && sizeof(LinkMemory)==548,"preview IPC layout");
inline bool validLink(const wchar_t* url){
    if(!wcscmp(url,L"https://steamcommunity.com/sharedfiles/filedetails/?id=2822676401&l=english"))return true;
    const wchar_t* prefixes[]={L"https://steamcommunity.com/sharedfiles/filedetails/?id=",L"https://www.gamemaps.com/details/"};
    for(auto prefix:prefixes){
        size_t n=wcslen(prefix);
        if(wcsncmp(url,prefix,n))continue;
        const auto suffix=url+n;
        return *suffix && wcslen(suffix)<=20 && wcsspn(suffix,L"0123456789")==wcslen(suffix);
    }
    return false;
}
struct Preview {
    HANDLE file=nullptr;
    std::atomic<PreviewMemory*> mapped{nullptr};
    LONG token=0;
    wchar_t current[48]{};
    GroupHint group{};
    PreviewInfo info{};
    wchar_t extra[2][80]{};
    MapAvailability availability=MapAvailability::Unknown;
    wchar_t englishName[128]{};
    BYTE pixels[256*128*4]{};
    bool shown=false;
    DWORD since=0;
    unsigned serial=0;
    void start(){
        if(mapped.load())return;
        wchar_t path[96];
        swprintf_s(path,L"Local\\ServerPlus13.%lu.preview",GetCurrentProcessId());
        file=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(PreviewMemory),path);
        if(!file)return;
        auto view=static_cast<PreviewMemory*>(MapViewOfFile(file,FILE_MAP_WRITE,0,0,sizeof(PreviewMemory)));
        if(!view){CloseHandle(file);file=nullptr;return;}
        InterlockedExchange(&view->request,0);
        InterlockedExchange(&view->response,0);
        view->englishCapacity=0x20080;
        view->links.format=linkFormat;
        mapped.store(view);
    }
    void stop(){
        if(auto view=mapped.exchange(nullptr))UnmapViewOfFile(view);
        if(file)CloseHandle(file);
        file=nullptr;
    }
    bool select(const wchar_t* code,bool refresh=false,const GroupHint& hint={}){
        bool changed=refresh || wcscmp(current,code)!=0 || memcmp(&group,&hint,sizeof(group))!=0;
        if(changed){
            group=hint;
            memset(extra,0,sizeof(extra));
            wcscpy_s(current,code);info={};englishName[0]=0;shown=false;since=GetTickCount();++serial;
            availability=MapAvailability::Unknown;
            token=token==LONG_MAX?1:token+1;
        }
        auto view=mapped.load();
        if(!view)return changed;
        InterlockedExchange(&view->heartbeat,static_cast<LONG>(GetTickCount()));
        bool requested=*code || *group.title;
        if(changed || (requested && view->request!=token)){
            InterlockedExchange(&view->request,0);
            memset(view->raw,0,sizeof(view->raw));wcscpy_s(view->raw,code);
            view->group=group;
            view->links.page=group.page;
            memset(view->links.extra,0,sizeof(view->links.extra));
            InterlockedExchange(&view->request,requested?token:0);
        }
        if(!requested || view->response!=token || shown)return changed;
        MemoryBarrier();
        PreviewInfo next=view->info;
        wchar_t parts[2][80];
        memcpy(parts,view->links.extra,sizeof(parts));
        auto status=static_cast<MapAvailability>(view->availability);
        wchar_t nextEnglish[128];
        memcpy(nextEnglish,view->englishName,sizeof(nextEnglish));
        nextEnglish[127]=0;
        if(next.state==2)memcpy(pixels,view->rgba,sizeof(pixels));
        MemoryBarrier();
        if(view->response!=token || next.state<0 || next.state>2)return changed;
        next.title[95]=next.chapter[79]=next.author[79]=next.source[55]=next.installed[47]=next.url[79]=0;
        if(!validLink(next.url))next.url[0]=0;
        if(*parts[0] || *parts[1]){
            parts[0][79]=parts[1][79]=0;
            if(!validLink(parts[0]) || !validLink(parts[1]) || !*next.url ||
               !wcsstr(next.url,L"steamcommunity.com/") || !wcsstr(parts[0],L"steamcommunity.com/") ||
               !wcsstr(parts[1],L"steamcommunity.com/") || !wcscmp(parts[0],parts[1]) ||
               !wcscmp(next.url,parts[0]) || !wcscmp(next.url,parts[1])){
                next.url[0]=0;
                memset(parts,0,sizeof(parts));
            }
        }
        if(status!=MapAvailability::Installed && status!=MapAvailability::Missing)status=MapAvailability::Unknown;
        if(memcmp(&next,&info,sizeof(info))!=0 || memcmp(parts,extra,sizeof(parts)) ||
           wcscmp(nextEnglish,englishName) || status!=availability){
            memcpy(extra,parts,sizeof(parts));
            availability=status;
            info=next;wcscpy_s(englishName,nextEnglish);shown=info.state==2;++serial;return true;
        }
        return changed;
    }
    bool url(char (&dest)[256],unsigned part=0)const{
        if(part>2 || (part && !*extra[0]))return false;
        const auto link=part?extra[part-1]:info.url;
        return validLink(link) && WideCharToMultiByte(CP_UTF8,0,link,-1,dest,256,nullptr,nullptr)>0;
    }
};
inline Preview preview;
}
