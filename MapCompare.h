#pragma once
#include "NativeSnapshot.h"
#include "GroupMaps.h"
#include "MapComparePath.h"

namespace ServerPlus { namespace MapCompare {
using namespace GroupLevel;

enum class Website { Missing, Empty, Other, Workshop, GameMaps };
struct Probe {
    Website website;
    unsigned long long pageId,workshopId;
    bool mission,hasWorkshop,version,author,hasBuiltin;
    int builtin;
};
inline unsigned long long number(const wchar_t* text,size_t limit=20){
    size_t length=wcslen(text);
    if(!length || length>limit || wcsspn(text,L"0123456789")!=length)return 0;
    errno=0;
    auto id=_wcstoui64(text,nullptr,10);
    return errno==ERANGE?0:id;
}
inline void readWebsite(KV* field,Probe& probe){
    if(!field)return;
    probe.website=Website::Other;
    if((value(field) && !*field->text) || (field->type==5 && field->wide && !*field->wide)){
        probe.website=Website::Empty;
        return;
    }
    wchar_t url[256]{};
    copyText(url,field);
    wchar_t* path=url;
    if(!_wcsnicmp(path,L"https://",8))path+=8;
    else if(!_wcsnicmp(path,L"http://",7))path+=7;
    else return;
    const wchar_t* prefixes[]={L"steamcommunity.com/sharedfiles/filedetails/?id=",
        L"steamcommunity.com/workshop/filedetails/?id=",L"steamcommunity.com/sharedfiles/filedetails?id=",
        L"steamcommunity.com/workshop/filedetails?id=",L"www.gamemaps.com/details/",L"gamemaps.com/details/"};
    for(auto prefix:prefixes){
        size_t length=wcslen(prefix);
        if(_wcsnicmp(path,prefix,length))continue;
        bool gameMaps=wcsstr(prefix,L"gamemaps.com")!=nullptr;
        auto digits=path+length;
        size_t n=wcslen(digits);
        if(gameMaps && n && digits[n-1]==L'/')digits[n-1]=0;
        probe.pageId=number(digits,gameMaps?12:20);
        if(probe.pageId)probe.website=gameMaps?Website::GameMaps:Website::Workshop;
        return;
    }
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
        readWebsite(find(mission,website),p);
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
};
struct Report {
    wchar_t stamp[32];
    unsigned version,pass,count;
    int selected;
    const char* state;
    Entry rows[1024];
};

inline bool scan(Sheet& sheet,Manager* mgr,Symbols* keys,Report& report,int selected=-1,GroupHint* hints=nullptr){
    static PendingMode rows[1024];
    int n=indexRows(sheet,rows,true);
    if(selected>=0){
        auto match=std::find_if(rows,rows+n,[&](const PendingMode& p){return p.index==unsigned(selected);});
        if(match==rows+n)return false;
        rows[0]=*match;
        n=1;
    }
    report.selected=selected;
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
    });
    if(selected>=0)return false;
    return hints?applyHints(sheet,rows,n,report.rows,hints):applyModes(sheet,rows,n);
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
inline Report pending[4]{};
inline bool waiting[4]{};
inline bool capture(Sheet& sheet,unsigned version,unsigned pass,int selected=-1,GroupHint* hints=nullptr){
    if(pass<1 || pass>4 || (pass==4)!=(selected>=0))return false;
    static Report report{};
    wcscpy_s(report.stamp,sheet.stamp);
    report.version=version;
    report.pass=pass;
    report.selected=selected;
    report.count=0;
    report.state="unavailable";
    bool changed=false;
    if(!disabled){
        __try{
            Manager* mgr;Symbols* keys;
            if(interfaces(mgr,keys))changed=scan(sheet,mgr,keys,report,selected,hints);
        }__except(EXCEPTION_EXECUTE_HANDLER){
            disabled=true;
            report.count=0;
            report.state="read_error";
        }
    }
    AcquireSRWLockExclusive(&lock);
    pending[pass-1]=report;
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
    fputs("\xef\xbb\xbf" "stamp\tversion\tpass\tstate\tlive\tmatched\tambiguous\ttitles\tchapters\n",file);
    // The helper writes MM-dd HH:mm:ss. Keep the colons in the timestamp.
    if(wcslen(report.stamp)==14 && wcsspn(report.stamp,L"0123456789- :")==14 &&
       report.stamp[2]==L'-' && report.stamp[5]==L' ' && report.stamp[8]==L':' && report.stamp[11]==L':')
        fprintf(file,"%ls",report.stamp);
    fprintf(file,"\t%u\t%u\t%s\t%u\t%u\t%u\t%u\t%u\n",report.version,report.pass,report.state,live,matched,ambiguous,titles,chapters);
    fputs("row\tmatch\tcomparison\traw\tf4_label\tcampaign\tdisplay_title\tchapter"
          "\tmission\twebsite\tpage_id\tworkshopid\tversion_present\tauthor_present\tbuiltin\n",file);
    const char* source[]={"none","local","connect","online"};
    const char* websites[]={"missing","empty","other","workshop","gamemaps"};
    for(unsigned i=0;i<report.count;i++){
        const auto& entry=report.rows[i];
        if(!entry.live)continue;
        fprintf(file,"%u\t%s\t%s\t",i+1,source[entry.priority],compare(entry));
        writeField(file,entry.raw);
        fputc('\t',file);writeField(file,entry.label);
        if(entry.conflict || entry.probeConflict || !entry.priority){fputs("\t\t\t\t\t\t\t\t\t\t\n",file);continue;}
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
        fputc('\n',file);
    }
    bool ok=!ferror(file);
    return fclose(file)==0 && ok && MoveFileExW(temporary,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline void pump(){
    static Report output{};
    for(unsigned i=0;i<4;i++){
        AcquireSRWLockExclusive(&lock);
        bool ready=waiting[i];
        if(ready){output=pending[i];waiting[i]=false;}
        ReleaseSRWLockExclusive(&lock);
        if(!ready)continue;
        wchar_t path[1024];
        if(swprintf_s(path,L"%s\\%lu-%u-pass%u-row%d.tsv",mapComparePath,GetCurrentProcessId(),
                      output.version,output.pass,output.selected+1)>0)write(output,path);
    }
}
}}
