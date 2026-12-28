#pragma once
#include "GroupLevel.h"

namespace ServerPlus { namespace GroupLevel {
struct Details {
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
struct Fields {
    int campaign,mission,title,chapter;
    explicit Fields(Symbols* keys):
        campaign(keys->symbol("campaign",false)),mission(keys->symbol("MissionInfo",false)),
        title(keys->symbol("DisplayTitle",false)),chapter(keys->symbol("chapter",false)){}
    Details read(KV* game) const {
        Details result{};
        copyText(result.campaign,find(game,campaign));
        copyText(result.title,find(find(game,mission),title));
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
    }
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
    if(!row.live || !usable(data.title) || !usable(data.campaign))return false;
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
        if(!n || _wcsnicmp(row.raw,data.title,n))return false;
    }
    return true;
}
template<class Match> inline GroupHint hintFor(const Row& row,const Match& match){
    GroupHint hint{};
    if(match.conflict || !compatible(row,match.native))return hint;
    wcscpy_s(hint.title,match.native.title);
    wcscpy_s(hint.campaign,match.native.campaign);
    hint.chapter=match.native.chapter;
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
inline bool fillMaps(Sheet& sheet,Manager* mgr,Symbols* keys,GroupHint* hints){
    static PendingMode rows[1024];
    static MapMatch matches[1024];
    int n=indexRows(sheet,rows,true);
    for(int i=0;i<n;i++)matches[rows[i].index]={};
    const Fields fields(keys);
    const int mode=keys->symbol("mode",false);
    collect(mgr,keys,rows,n,[&](PendingMode& p,KV* game,int priority){
        record(matches[p.index],fields.read(game),priority);
        recordMode(p,game,priority,mode);
    });
    return applyHints(sheet,rows,n,matches,hints);
}
inline bool supplementMaps(Sheet& sheet,GroupHint* hints){
    if(disabled || !sheet.count || sheet.magic==cachedMagic)return false;
    __try{
        Manager* mgr;Symbols* keys;
        return interfaces(mgr,keys) && fillMaps(sheet,mgr,keys,hints);
    }__except(EXCEPTION_EXECUTE_HANDLER){disabled=true;return false;}
}
// Only replace unresolved labels. Preserve the original Steam value for the detail view.
inline const wchar_t* mapLabel(const Row& row,const GroupHint& hint,wchar_t (&out)[160]){
    const bool broken=wcschr(row.raw,L'\ufffd')!=nullptr;
    if(!*hint.title || (!broken && *row.raw && wcscmp(row.map,row.raw)))return row.map;
    const auto bracket=wcschr(row.raw,L'[');
    if(!broken && bracket && wcschr(bracket,L']'))return row.map;
    const wchar_t* title=hint.title;
    if(!broken && !bracket && *row.raw && wcsspn(row.raw,L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")!=wcslen(row.raw))
        title=row.raw;
    if(hint.chapter)swprintf_s(out,L"%s [第%d章]",title,hint.chapter);
    else wcscpy_s(out,title);
    for(auto& ch:out){if(!ch)break;if(ch==L'·')ch=L'-';}
    return out;
}
}}
