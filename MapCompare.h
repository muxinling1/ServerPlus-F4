#pragma once
#include "NativeSnapshot.h"
#include "GroupMaps.h"
#include "MapComparePath.h"

namespace ServerPlus { namespace MapCompare {
using namespace GroupLevel;

struct Probe : Page {
    char host[64],shape[96];
    unsigned long long workshopId;
    bool mission,hasWorkshop,version,author,hasBuiltin;
    int builtin;
};
// Only export a recognized public site and path structure. Never log a
// server-provided hostname, query value, file name, or fragment.
inline void pattern(KV* field,Probe& p){
    wchar_t url[512]{};
    copyText(url,field);
    const wchar_t* start=url;
    if(!_wcsnicmp(start,L"https://",8))start+=8;
    else if(!_wcsnicmp(start,L"http://",7))start+=7;
    else{strcpy_s(p.host,"non_web");return;}
    const wchar_t* stop=start+wcscspn(start,L"/?#");
    strcpy_s(p.host,"external");
    for(auto site:{"steamcommunity.com","gamemaps.com","l4dmaps.com","steampowered.com","steamusercontent.com",
                   "baidu.com","123pan.com","github.com","moddb.com","qq.com","bilibili.com","l4d2.cc"}){
        char domain[128]{};
        int length=int(stop-start);
        if(length<=0 || length>=128 || !WideCharToMultiByte(CP_UTF8,0,start,length,domain,127,nullptr,nullptr))break;
        size_t n=strlen(domain),len=strlen(site);
        if(n>=len && (n==len || domain[n-len-1]=='.') && !_stricmp(domain+n-len,site)){
            strcpy_s(p.host,site);break;
        }
    }
    while(*stop==L'/' && strlen(p.shape)<55){
        auto segment=++stop;
        stop+=wcscspn(stop,L"/?#");
        size_t n=stop-segment;
        if(!n)continue;
        const char* kind=wcsspn(segment,L"0123456789")==n?"/:id":"/:text";
        if(n==8 && !_wcsnicmp(segment,L"workshop",8))kind="/workshop";
        if(n==11 && !_wcsnicmp(segment,L"sharedfiles",11))kind="/sharedfiles";
        if(n==11 && !_wcsnicmp(segment,L"filedetails",11))kind="/filedetails";
        if(n==7 && !_wcsnicmp(segment,L"details",7))kind="/details";
        strcat_s(p.shape,kind);
    }
    if(*stop==L'?')strcat_s(p.shape,wcsstr(stop,L"id=")?"?id":"?params");
    if(wcschr(stop,L'#'))strcat_s(p.shape,"#fragment");
}
struct ProbeFields {
    int website,workshop,version,author,builtin;
    explicit ProbeFields(Symbols* keys):
        website(keys->symbol("Website",false)),workshop(keys->symbol("workshopid",false)),
        version(keys->symbol("Version",false)),author(keys->symbol("Author",false)),
        builtin(keys->symbol("builtin",false)){}
    Probe read(KV* mission)const{
        Probe p{};
        if(!mission)return p;
        p.mission=true;
        auto field=find(mission,website);
        readWebsite(field,p);
        if(p.website==Website::Other)pattern(field,p);
        auto id=find(mission,workshop);
        p.hasWorkshop=id!=nullptr;
        p.workshopId=readId(id);
        p.version=find(mission,version)!=nullptr;
        p.author=find(mission,author)!=nullptr;
        auto flag=find(mission,builtin);
        p.hasBuiltin=flag!=nullptr;
        p.builtin=-1;
        if(flag){
            wchar_t text[4]{};
            copyText(text,flag);
            if(flag->type==2 && (flag->number==0 || flag->number==1))p.builtin=flag->number;
            else if(!wcscmp(text,L"0") || !wcscmp(text,L"1"))p.builtin=text[0]-L'0';
        }
        return p;
    }
};
struct Entry {
    wchar_t raw[48],label[96];
    Details native;
    Probe probe;
    int priority;
    bool live,conflict,probeConflict;
    bool accepted,linked;
};
struct NativeOnly {
    unsigned slot;
    int row;
    bool accepted,linked;
    Probe probe;
    GroupIdentity identity;
};
struct Report {
    wchar_t stamp[32];
    unsigned version,pass,count;
    int selected;
    const char* state;
    unsigned seen,extraCount;
    const char* availability;
    const char* link;
    bool samePage;
    wchar_t detailTitle[96];
    Entry rows[1024];
    NativeOnly extra[4096];
};

inline bool scan(Sheet& sheet,Manager* mgr,Symbols* keys,Report& report,int selected=-1,GroupHint* hints=nullptr){
    static PendingMode rows[1024];
    int n=indexRows(sheet,rows,true);
    if(selected>=0){
        auto match=std::find_if(rows,rows+n,[&](const PendingMode& p){return p.index==unsigned(selected);});
        if(match==rows+n){report.count=report.extraCount=report.seen=0;report.state="selection_changed";return false;}
        rows[0]=*match;
        n=1;
    }
    report.selected=selected;
    report.seen=report.extraCount=0;
    report.availability="not_selected";
    report.link="not_selected";
    report.samePage=false;
    report.detailTitle[0]=0;
    report.count=sheet.count;
    report.state="ok";
    for(unsigned i=0;i<sheet.count;i++){
        auto& row=sheet.rows[i];
        auto& entry=report.rows[i];
        entry={};
        if(!row.live || (selected>=0 && i!=unsigned(selected)))continue;
        entry.live=true;
        wcscpy_s(entry.raw,row.raw);
        wcscpy_s(entry.label,row.map);
    }
    const Fields fields(keys);
    Unlisted unlisted(sheet,hints,fields,keys);
    const int addresses[]={keys->symbol("adronline",false),keys->symbol("connectstring",false),keys->symbol("adrlocal",false)};
    const ProbeFields probes(keys);
    const int mode=keys->symbol("mode",false);
    collect(mgr,keys,rows,n,[&](PendingMode& p,KV* game,int priority){
        auto& entry=report.rows[p.index];
        auto probe=probes.read(find(game,fields.mission));
        const auto& old=entry.probe;
        if(priority==entry.priority && (old.website!=probe.website || old.pageId!=probe.pageId ||
            old.workshopId!=probe.workshopId || old.hasWorkshop!=probe.hasWorkshop ||
            old.mission!=probe.mission || old.version!=probe.version || old.author!=probe.author ||
            old.builtin!=probe.builtin || old.hasBuiltin!=probe.hasBuiltin))entry.probeConflict=true;
        if(priority>entry.priority){
            entry.probe=probe;
            entry.probeConflict=false;
        }
        record(entry,fields.read(game),priority);
        recordMode(p,game,priority,mode);
    },[&](int slot,KV* sv,KV* game,int matched){
        ++report.seen;
        if(selected>=0 || matched>=0 || report.extraCount>=4096)return;
        auto& extra=report.extra[report.extraCount++];
        extra={};
        extra.slot=slot+1;
        extra.row=-1;
        auto details=fields.read(game);
        wcscpy_s(extra.identity.campaign,details.campaign);
        if(wcslen(details.title)<128)wcscpy_s(extra.identity.title,details.title);
        extra.identity.chapter=details.chapter;
        extra.probe=probes.read(find(game,fields.mission));
        if(!sv)return;
        if(report.pass==3 && hints){
            int index=unlisted.add(sv,game);
            if(index>=0){
                extra.accepted=hints[index].chapter!=0;
                extra.linked=*hints[index].page.url!=0;
            }
        }
        for(int key:addresses){
            auto address=value(find(sv,key));
            if(!address || strnlen_s(address,32)>=32)continue;
            for(unsigned i=0;i<report.count;i++){
                const auto& row=sheet.rows[i];
                if(row.live)continue;
                char expected[32];
                sprintf_s(expected,"%u.%u.%u.%u:%u",row.ip>>24,(row.ip>>16)&255,(row.ip>>8)&255,row.ip&255,unsigned(row.port));
                if(!strcmp(expected,address)){extra.row=int(i);return;}
            }
        }
    });
    bool changed=false;
    if(selected<0)changed=hints?applyHints(sheet,rows,n,report.rows,hints):applyModes(sheet,rows,n);
    else if(hints && n==1){
        auto& entry=report.rows[selected];
        auto next=hintFor(sheet.rows[selected],entry);
        if(entry.priority && memcmp(&hints[selected],&next,sizeof(next))){
            hints[selected]=next;
            changed=true;
        }
    }
    for(int i=0;i<n;i++){
        auto index=rows[i].index;
        auto& entry=report.rows[index];
        const auto hint=hints?hints[index]:hintFor(sheet.rows[index],entry);
        entry.accepted=usable(hint.title) || *hint.campaign;
        entry.linked=*hint.page.url!=0;
        wchar_t label[160]{};
        wcsncpy_s(entry.label,mapLabel(sheet.rows[index],hint,label),_TRUNCATE);
    }
    return changed || unlisted.changed;
}
inline const char* compare(const Entry& entry){
    if(!entry.priority)return "unmatched";
    if(entry.conflict || entry.probeConflict)return "ambiguous";
    const auto& native=entry.native;
    if(!*native.title)return "no_title";
    if(!*entry.raw)return "empty_raw";
    const auto bracket=wcschr(entry.raw,L'[');
    if(bracket && native.chapter){
        wchar_t* end=nullptr;
        long number=wcstol(bracket+1,&end,10);
        if(*end==L'/' && number>0 && number!=native.chapter)return "chapter_mismatch";
    }
    const auto bad=wcschr(entry.raw,L'\ufffd');
    const wchar_t* stop=bracket?bracket:entry.raw+wcslen(entry.raw);
    if(bad && bad<stop)stop=bad;
    while(stop>entry.raw && stop[-1]==L' ')--stop;
    size_t length=stop-entry.raw;
    if(!length || _wcsnicmp(entry.raw,native.title,length))return "different";
    if(bad)return "truncated_prefix";
    return native.title[length]?"different":"same_title";
}

// The worker receives only copied map fields. No host names or endpoints are exported.
inline SRWLOCK lock=SRWLOCK_INIT;
inline void copyReport(Report& dest,const Report& src){
    memcpy(&dest,&src,offsetof(Report,rows)+src.count*sizeof(Entry));
    memcpy(dest.extra,src.extra,src.extraCount*sizeof(NativeOnly));
}
inline Report pending[5]{};
inline bool waiting[5]{};
inline bool capture(Sheet& sheet,unsigned version,unsigned pass,int selected=-1,GroupHint* hints=nullptr,bool valid=false){
    if(pass<1 || pass>5 || (pass>=4)!=(selected>=0))return false;
    static Report report{};
    wcscpy_s(report.stamp,sheet.stamp);
    report.version=version;
    report.pass=pass;
    report.selected=selected;
    report.count=report.seen=report.extraCount=0;
    report.state="unavailable";
    bool changed=false;
    if(!disabled){
        __try{
            Manager* mgr;Symbols* keys;
            if(interfaces(mgr,keys))changed=scan(sheet,mgr,keys,report,selected,hints);
        }__except(EXCEPTION_EXECUTE_HANDLER){
            disabled=true;
            report.count=report.seen=report.extraCount=0;
            report.state="read_error";
        }
    }
    if(selected>=0 && valid && report.count && preview.info.title[0] && !changed &&
       !wcscmp(preview.current,sheet.rows[selected].raw) && hints &&
       !memcmp(&preview.group,&hints[selected],sizeof(GroupHint))){
        wcscpy_s(report.detailTitle,preview.info.title);
        report.link=validLink(preview.info.url)?"visible":"none";
        report.availability=preview.availability==MapAvailability::Installed?"installed":
            preview.availability==MapAvailability::Missing?"missing":"unknown";
        report.samePage=*hints[selected].page.url && !wcscmp(hints[selected].page.url,preview.info.url);
    }else if(selected>=0){
        report.link=report.availability="pending";
    }
    AcquireSRWLockExclusive(&lock);
    copyReport(pending[pass-1],report);
    waiting[pass-1]=true;
    ReleaseSRWLockExclusive(&lock);
    return changed;
}
inline void writeField(FILE* file,const wchar_t* field){
    char utf8[1024]{};
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,field,-1,utf8,sizeof(utf8),nullptr,nullptr))return;
    // Reject address-like text even if a server put it in a map field.
    int dots=0;
    for(char* p=utf8;*p;++p){
        if(*p=='.' && p!=utf8 && p[-1]>='0' && p[-1]<='9' && p[1]>='0' && p[1]<='9')++dots;
        if(dots>=3 || *p==':' || *p=='\\' || *p=='@' || *p=='?' || *p=='=' ||
            (*p=='/' && (p==utf8 || p[-1]<'0' || p[-1]>'9' || p[1]<'0' || p[1]>'9')) ||
            (p==utf8 && (*p=='+' || *p=='-'))){
            fputs("[redacted]",file);
            return;
        }
        if(static_cast<unsigned char>(*p)<32 || *p==127)*p=' ';
    }
    fputs(utf8,file);
}
inline bool write(const Report& report,const wchar_t* path){
    wchar_t temporary[1024];
    if(swprintf_s(temporary,L"%s.tmp",path)<0)return false;
    FILE* file=nullptr;
    if(_wfopen_s(&file,temporary,L"wb") || !file)return false;
    unsigned live=0,matched=0,ambiguous=0,titles=0,chapters=0;
    for(unsigned i=0;i<report.count;i++){
        const auto& entry=report.rows[i];
        if(!entry.live)continue;
        ++live;
        if(!entry.priority)continue;
        ++matched;
        if(entry.conflict || entry.probeConflict){++ambiguous;continue;}
        if(*entry.native.title)++titles;
        if(entry.native.chapter)++chapters;
    }
    fputs("\xef\xbb\xbf" "stamp\tversion\tpass\tstate\tlive\tmatched\tambiguous\ttitles\tchapters\tnative_entries\tnative_only\tf4_inactive\n",file);
    // The helper writes MM-dd HH:mm:ss. Keep the colons in the timestamp.
    if(wcslen(report.stamp)==14 && wcsspn(report.stamp,L"0123456789- :")==14 &&
       report.stamp[2]==L'-' && report.stamp[5]==L' ' && report.stamp[8]==L':' && report.stamp[11]==L':')
        fprintf(file,"%ls",report.stamp);
    unsigned inactive=0;
    for(unsigned i=0;i<report.extraCount;i++)if(report.extra[i].row>=0)++inactive;
    fprintf(file,"\t%u\t%u\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t",report.version,report.pass,report.state,live,matched,ambiguous,titles,chapters,report.seen);
    if(report.selected<0)fprintf(file,"%u\t%u",report.extraCount-inactive,inactive);
    else fputc('\t',file);
    fputc('\n',file);
    fputs("row\tmatch\tcomparison\traw\tf4_label\tcampaign\tdisplay_title\tchapter"
          "\tmission\twebsite\tpage_id\tworkshopid\tversion_present\tauthor_present\tbuiltin"
          "\tsite\tpath_shape\tf4_hint\tf4_page\tdetail_link\tsame_page\tinstallation\tdetail_title\n",file);
    const char* source[]={"none","local","connect","online"};
    const char* websites[]={"missing","empty","other","workshop","gamemaps"};
    for(unsigned i=0;i<report.count;i++){
        const auto& entry=report.rows[i];
        if(!entry.live)continue;
        fprintf(file,"%u\t%s\t%s\t",i+1,source[entry.priority],compare(entry));
        writeField(file,entry.raw);
        fputc('\t',file);writeField(file,entry.label);
        if(entry.conflict || entry.probeConflict || !entry.priority){
            fputs("\t\t\t\t\t\t\t\t\t\t\t\t",file);
        }else{
            fputc('\t',file);writeField(file,entry.native.campaign);
            fputc('\t',file);writeField(file,entry.native.title);
            fputc('\t',file);
            if(entry.native.chapter)fprintf(file,"%d",entry.native.chapter);
            const auto& probe=entry.probe;
            fprintf(file,"\t%d\t%s\t",probe.mission,websites[int(probe.website)]);
            if(probe.pageId)fprintf(file,"%llu",probe.pageId);
            fputc('\t',file);
            if(probe.workshopId)fprintf(file,"%llu",probe.workshopId);
            else if(probe.hasWorkshop)fputs("zero_or_invalid",file);
            fprintf(file,"\t%d\t%d\t",probe.version,probe.author);
            if(probe.hasBuiltin)fputs(probe.builtin<0?"invalid":probe.builtin?"1":"0",file);
            fprintf(file,"\t%s\t%s",probe.host,probe.shape);
        }
        fprintf(file,"\t%d\t%d\t%s\t%d\t%s\t",entry.accepted,entry.linked,report.link,report.samePage,report.availability);
        writeField(file,report.detailTitle);
        fputc('\n',file);
    }
    for(unsigned i=0;i<report.extraCount;i++){
        const auto& entry=report.extra[i];
        const auto& p=entry.probe;
        if(entry.row>=0)fprintf(file,"%d\tinactive",entry.row+1);
        else fprintf(file,"native-%u\tnative_only",entry.slot);
        fputs("\tno_live_row\t\t\t",file);
        writeField(file,entry.identity.campaign);
        fputc('\t',file);writeField(file,entry.identity.title);
        fprintf(file,"\t%d\t%d\t%s\t",entry.identity.chapter,p.mission,websites[int(p.website)]);
        if(p.pageId)fprintf(file,"%llu",p.pageId);
        fputc('\t',file);
        if(p.workshopId)fprintf(file,"%llu",p.workshopId);
        fprintf(file,"\t%d\t%d\t",p.version,p.author);
        if(p.hasBuiltin)fputs(p.builtin<0?"invalid":p.builtin?"1":"0",file);
        fprintf(file,"\t%s\t%s\t%d\t%d\tnot_selected\t0\tnot_selected\t",p.host,p.shape,entry.accepted,entry.linked);
        fputc('\n',file);
    }
    bool ok=!ferror(file);
    return fclose(file)==0 && ok && MoveFileExW(temporary,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline void pump(){
    static Report output{};
    for(unsigned i=0;i<5;i++){
        AcquireSRWLockExclusive(&lock);
        bool ready=waiting[i];
        if(ready){copyReport(output,pending[i]);waiting[i]=false;}
        ReleaseSRWLockExclusive(&lock);
        if(!ready)continue;
        wchar_t path[1024];
        if(swprintf_s(path,L"%s\\%lu-%u-pass%u-row%d.tsv",mapComparePath,GetCurrentProcessId(),
                      output.version,output.pass,output.selected+1)>0)write(output,path);
    }
}
}}
