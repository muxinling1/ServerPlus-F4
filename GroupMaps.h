#pragma once
#include "GroupLevel.h"

namespace ServerPlus { namespace GroupLevel {
struct Details {
    GroupPage page;
    wchar_t author[80];
    wchar_t campaign[128],title[256];
    int chapter;
};
// Copy the values while the engine owns them. Never queue a KeyValues pointer.
template<size_t N> inline void copyText(wchar_t (&out)[N],KV* field){
    if(!field)return;
    if(field->type==5 && field->wide && wcsnlen_s(field->wide,N)<N)
        wcscpy_s(out,field->wide);
    const char* text=value(field);
    if(text && strnlen_s(text,N*4)<N*4 &&
       !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,out,N))out[0]=0;
}
enum class Website { Missing, Empty, Other, Workshop, GameMaps };
struct Page {
    Website website;
    unsigned long long pageId;
};
inline unsigned long long number(const wchar_t* text,size_t limit=20){
    size_t length=wcslen(text);
    if(!length || length>limit || wcsspn(text,L"0123456789")!=length)return 0;
    errno=0;
    auto id=_wcstoui64(text,nullptr,10);
    return errno==ERANGE?0:id;
}
inline void readWebsite(KV* field,Page& probe){
    if(!field)return;
    probe.website=Website::Other;
    if((value(field) && !*field->text) || (field->type==5 && field->wide && !*field->wide)){
        probe.website=Website::Empty;
        return;
    }
    wchar_t url[512]{};
    copyText(url,field);
    if(wcspbrk(url,L"\r\n\t\\ "))return;
    wchar_t* path=url;
    if(!_wcsnicmp(path,L"https://",8))path+=8;
    else if(!_wcsnicmp(path,L"http://",7))path+=7;
    else if(!wcsncmp(path,L"//",2))path+=2;
    else if(wcschr(path,L':'))return;
    if(auto hash=wcschr(path,L'#'))*hash=0;
    if(!_wcsnicmp(path,L"www.",4))path+=4;
    // Reconstruct only a public item ID. Never forward tracking or redirect parameters.
    if(!_wcsnicmp(path,L"l4dmaps.com/",12)){
        // Preserve the legacy details page ID, never an arbitrary redirect target.
        auto query=wcschr(path,L'?');
        if(!query)return;
        *query++=0;
        if(_wcsicmp(path,L"l4dmaps.com/details.php") && _wcsicmp(path,L"l4dmaps.com/map.php"))return;
        while(query && *query){
            auto arg=query;
            query=wcschr(arg,L'&');
            if(query)*query++=0;
            const wchar_t* digits=!_wcsnicmp(arg,L"file=",5)?arg+5:!_wcsnicmp(arg,L"id=",3)?arg+3:nullptr;
            if(!digits)continue;
            if(probe.pageId || !(probe.pageId=number(digits,12))){probe.pageId=0;return;}
        }
        if(probe.pageId)probe.website=Website::GameMaps;
        return;
    }
    if(!_wcsnicmp(path,L"steamcommunity.com/",19)){
        auto query=wcschr(path,L'?');
        if(!query)return;
        *query++=0;
        if(path[wcslen(path)-1]==L'/')path[wcslen(path)-1]=0;
        if(_wcsicmp(path,L"steamcommunity.com/sharedfiles/filedetails") &&
           _wcsicmp(path,L"steamcommunity.com/sharedfiles/filedetails.php") &&
           _wcsicmp(path,L"steamcommunity.com/workshop/filedetails.php") &&
           _wcsicmp(path,L"steamcommunity.com/workshop/filedetails"))return;
        while(query && *query){
            auto arg=query;
            query=wcschr(arg,L'&');
            if(query)*query++=0;
            if(_wcsnicmp(arg,L"id=",3))continue;
            if(probe.pageId || !(probe.pageId=number(arg+3))){probe.pageId=0;return;}
        }
        if(probe.pageId)probe.website=Website::Workshop;
        return;
    }
    if(auto query=wcschr(path,L'?'))*query=0;
    constexpr wchar_t prefix[]=L"gamemaps.com/details/";
    if(_wcsnicmp(path,prefix,_countof(prefix)-1))return;
    auto digits=path+_countof(prefix)-1;
    size_t n=wcslen(digits);
    if(n && digits[n-1]==L'/')digits[n-1]=0;
    probe.pageId=number(digits,12);
    if(probe.pageId)probe.website=Website::GameMaps;
}
inline unsigned long long readId(KV* field){
    if(!field)return 0;
    if(field->type==2)return field->number>0?field->number:0;
    // KeyValues stores TYPE_UINT64 in the byte buffer used by string values.
    if(field->type==7 && field->text){
        unsigned long long id=0;
        memcpy(&id,field->text,sizeof(id));
        return id;
    }
    wchar_t text[24]{};
    copyText(text,field);
    return number(text);
}
inline GroupPage downloadPage(KV* website,KV* builtin,KV* version,KV* workshop){
    GroupPage result{};
    wchar_t flag[4]{};
    copyText(flag,builtin);
    if(builtin && (builtin->type==2?builtin->number!=0:wcscmp(flag,L"0")!=0))return result;
    copyText(result.version,version);
    if(version && version->type==2)swprintf_s(result.version,L"%d",version->number);
    Page page{};
    readWebsite(website,page);
    auto id=readId(workshop);
    if(!page.pageId && id)
        page={Website::Workshop,id};
    if(!page.pageId || (id && page.website==Website::Workshop && page.pageId!=id))return result;
    const auto format=page.website==Website::Workshop?
        L"https://steamcommunity.com/sharedfiles/filedetails/?id=%llu":L"https://www.gamemaps.com/details/%llu";
    swprintf_s(result.url,format,page.pageId);
    return result;
}
struct Fields {
    int campaign,mission,title,chapter,website,builtin,version,workshop,author;
    explicit Fields(Symbols* keys):
        campaign(keys->symbol("campaign",false)),mission(keys->symbol("MissionInfo",false)),
        title(keys->symbol("DisplayTitle",false)),chapter(keys->symbol("chapter",false)),
        website(keys->symbol("Website",false)),builtin(keys->symbol("builtin",false)),version(keys->symbol("Version",false)),
        workshop(keys->symbol("workshopid",false)),author(keys->symbol("Author",false)){}
    Details read(KV* game) const {
        Details result{};
        copyText(result.campaign,find(game,campaign));
        auto info=find(game,mission);
        copyText(result.title,find(info,title));
        result.page=downloadPage(find(info,website),find(info,builtin),find(info,version),find(info,workshop));
        copyText(result.author,find(info,author));
        auto part=find(game,chapter);
        if(part && part->type==2)result.chapter=part->number;
        if(auto text=value(part)){
            char* end=nullptr;
            long number=strtol(text,&end,10);
            if(end!=text && !*end)result.chapter=number;
        }
        if(result.chapter<1 || result.chapter>999)result.chapter=0;
        return result;
    }
};
template<class Match> inline void record(Match& entry,const Details& next,int priority){
    if(priority>entry.priority){
        entry.native=next;
        entry.priority=priority;
        entry.conflict=false;
    }else if(wcscmp(entry.native.campaign,next.campaign) ||
             wcscmp(entry.native.title,next.title) || entry.native.chapter!=next.chapter){
        entry.conflict=true;
    }else if(memcmp(&entry.native.page,&next.page,sizeof(GroupPage))){
        entry.native.page={};
    }
    if(wcscmp(entry.native.author,next.author))entry.native.author[0]=0;
}
struct MapMatch {
    Details native;
    int priority;
    bool conflict;
};
inline bool usable(const wchar_t* text){
    if(!*text || *text==L'#' || wcslen(text)>=128)return false;
    for(;*text;++text)if(*text<32 || *text==127 || *text==L'\ufffd')return false;
    return true;
}
inline bool compatible(const Row& row,const Details& data){
    if(!row.live || (!usable(data.title) && !usable(data.campaign)))return false;
    const auto bracket=wcschr(row.raw,L'[');
    if(bracket && data.chapter){
        wchar_t* end=nullptr;
        long part=wcstol(bracket+1,&end,10);
        if(end!=bracket+1 && *end==L'/' && part!=data.chapter)return false;
    }
    // A broken UTF-8 suffix can only be extended if the visible title agrees.
    const auto broken=wcschr(row.raw,L'\ufffd');
    if(broken){
        const auto stop=bracket && bracket<broken?bracket:broken;
        size_t n=stop-row.raw;
        while(n && row.raw[n-1]==L' ')--n;
        if(!n || _wcsnicmp(row.raw,data.title,n)){
            // A2S may publish a localized alias before a truncated chapter.
            // Pass it to the catalog only with a live mission ID and chapter.
            if(!bracket || bracket>broken || !data.chapter || !usable(data.campaign) || n<2 ||
               WideCharToMultiByte(CP_UTF8,0,row.raw,int(broken-row.raw),nullptr,0,nullptr,nullptr)<28)return false;
            bool named=false;
            for(auto p=bracket+1;p<broken;p++)if(*p>=0x4e00 && *p<=0x9fff)named=true;
            if(!named)return false;
        }
    }
    return true;
}
template<class Match> inline GroupHint hintFor(const Row& row,const Match& match){
    GroupHint hint{};
    if(match.conflict || !compatible(row,match.native))return hint;
    if(usable(match.native.title))wcscpy_s(hint.title,match.native.title);
    // Keep unresolved localization keys distinct from an absent title.
    // Only the latter may be recovered from a unique local mission ID.
    else if(*match.native.title)wcscpy_s(hint.title,L"#");
    if(usable(match.native.campaign))wcscpy_s(hint.campaign,match.native.campaign);
    hint.chapter=match.native.chapter;
    hint.page=match.native.page;
    if(usable(match.native.author))wcscpy_s(hint.author,match.native.author);
    return hint;
}
template<class Match> inline bool applyHints(Sheet& sheet,PendingMode* rows,int n,const Match* matches,GroupHint* hints){
    bool changed=applyModes(sheet,rows,n);
    for(int i=0;i<n;i++){
        unsigned index=rows[i].index;
        GroupHint next=hintFor(sheet.rows[index],matches[index]);
        if(memcmp(&hints[index],&next,sizeof(next))){
            hints[index]=next;
            changed=true;
        }
    }
    return changed;
}
// Only the panel's private snapshot is extended. A cache-only row has no
// live response and cannot be used for joining or for querying server rules.
struct Unlisted {
    Sheet& sheet;
    GroupHint* hints;
    const Fields& fields;
    int addresses[3],name,mode;
    bool changed=false;
    bool conflicts[1024]{};
    Unlisted(Sheet& list,GroupHint* output,const Fields& f,Symbols* keys):
        sheet(list),hints(output),fields(f),
        addresses{keys->symbol("adronline",false),keys->symbol("connectstring",false),keys->symbol("adrlocal",false)},
        name(keys->symbol("name",false)),mode(keys->symbol("mode",false)){}
    int add(KV* server,KV* game){
        if(!server || !hints)return -1;
        auto flag=find(find(game,fields.mission),fields.builtin);
        wchar_t builtin[4]{};
        copyText(builtin,flag);
        if(!flag || (flag->type==2?flag->number!=0:wcscmp(builtin,L"0")!=0))return -1;
        Endpoint endpoint=0;
        for(int key:addresses){
            endpoint=parseEndpoint(value(find(server,key)));
            if(endpoint)break;
        }
        if(!endpoint)return -1;
        unsigned ip=unsigned(endpoint>>16);
        auto port=static_cast<unsigned short>(endpoint);
        unsigned index=0;
        for(;index<sheet.count;index++){
            auto& row=sheet.rows[index];
            if(row.ip==ip && row.port==port)break;
        }
        if(index>=1024 || conflicts[index] || (index<sheet.count && sheet.rows[index].live))return -1;
        MapMatch match{};
        match.native=fields.read(game);
        Row candidate{};
        candidate.live=1;
        auto hint=hintFor(candidate,match);
        if(!hint.chapter || !*hint.campaign || !usable(hint.title))return -1;
        if(index==sheet.count){
            candidate.live=0;candidate.ip=ip;candidate.port=port;
            candidate.misses=3;
            copyText(candidate.name,find(server,name));
            if(!clean(candidate.name) || !*candidate.name)wcscpy_s(candidate.name,L"Steam 组服务器");
            wcscpy_s(candidate.players,L"—");wcscpy_s(candidate.ping,L"未响应");
            sheet.rows[sheet.count++]=candidate;
        }else if(hints[index].chapter){
            if(memcmp(&hints[index],&hint,sizeof(hint))){
                hints[index]={};
                conflicts[index]=true;
                changed=true;
            }
            return int(index);
        }
        auto& row=sheet.rows[index];
        row.mode=static_cast<unsigned char>(modeCode(value(find(game,mode))));
        row.raw[0]=row.map[0]=0;
        hints[index]=hint;
        changed=true;
        return int(index);
    }
};
inline bool fillMaps(Sheet& sheet,Manager* mgr,Symbols* keys,GroupHint* hints,int selected=-1,bool includeUnlisted=false){
    static PendingMode rows[1024];
    static MapMatch matches[1024];
    int n=indexRows(sheet,rows,true);
    if(selected>=0){
        auto p=std::find_if(rows,rows+n,[&](const PendingMode& row){return row.index==unsigned(selected);});
        if(p==rows+n)return false;
        rows[0]=*p;
        n=1;
    }
    for(int i=0;i<n;i++)matches[rows[i].index]={};
    const Fields fields(keys);
    Unlisted extra(sheet,hints,fields,keys);
    const int mode=keys->symbol("mode",false);
    collect(mgr,keys,rows,n,[&](PendingMode& p,KV* game,int priority){
        record(matches[p.index],fields.read(game),priority);
        recordMode(p,game,priority,mode);
    },[&](int,KV* server,KV* game,int matched){
        if(includeUnlisted && selected<0 && matched<0)extra.add(server,game);
    });
    if(selected>=0){
        if(!matches[selected].priority)return false;
        auto next=hintFor(sheet.rows[selected],matches[selected]);
        if(!memcmp(&hints[selected],&next,sizeof(next)))return false;
        hints[selected]=next;
        return true;
    }
    return applyHints(sheet,rows,n,matches,hints) || extra.changed;
}
inline bool supplementMaps(Sheet& sheet,GroupHint* hints,int selected=-1,bool includeUnlisted=false){
    if(disabled || !sheet.count || sheet.magic==cachedMagic)return false;
    __try{
        Manager* mgr;Symbols* keys;
        return interfaces(mgr,keys) && fillMaps(sheet,mgr,keys,hints,selected,includeUnlisted);
    }__except(EXCEPTION_EXECUTE_HANDLER){disabled=true;return false;}
}
// Only replace unresolved labels. Preserve the original Steam value for the detail view.
inline const wchar_t* mapLabel(const Row& row,const GroupHint& hint,wchar_t (&out)[160]){
    const auto broken=wcschr(row.raw,L'\ufffd');
    if(!usable(hint.title) || (!broken && *row.raw && wcscmp(row.map,row.raw)))return row.map;
    const auto bracket=wcschr(row.raw,L'[');
    if(!broken && bracket && wcschr(bracket,L']'))return row.map;
    const wchar_t* title=hint.title;
    wchar_t localized[48]{};
    if(broken && bracket && bracket<broken){
        size_t n=bracket-row.raw;
        while(n && row.raw[n-1]==L' ')--n;
        if(n && _wcsnicmp(row.raw,hint.title,n)){
            wcsncpy_s(localized,row.raw,n);
            title=localized;
        }
    }
    if(!broken && !bracket && *row.raw && wcsspn(row.raw,L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")!=wcslen(row.raw) &&
       (WideCharToMultiByte(CP_UTF8,0,row.raw,-1,nullptr,0,nullptr,nullptr)<30 ||
        _wcsnicmp(row.raw,hint.title,wcslen(row.raw))))
        title=row.raw;
    if(hint.chapter)swprintf_s(out,L"%s [第%d章]",title,hint.chapter);
    else wcscpy_s(out,title);
    for(auto& ch:out){if(!ch)break;if(ch==L'·')ch=L'-';}
    return out;
}
}}
