#pragma once
#include "NativeSnapshot.h"
#include "GroupLevel.h"
#include "MapComparePath.h"

namespace ServerPlus { namespace MapCompare {
using namespace GroupLevel;

struct Details {
    wchar_t campaign[128],title[256];
    int chapter;
};
struct Entry {
    wchar_t raw[48],label[96];
    Details native;
    int priority;
    bool live,conflict;
};
struct Report {
    wchar_t stamp[32];
    unsigned version,pass,count;
    const char* state;
    Entry rows[1024];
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
inline void record(Entry& entry,const Details& next,int priority){
    if(priority>entry.priority){
        entry.native=next;
        entry.priority=priority;
        entry.conflict=false;
    }else if(wcscmp(entry.native.campaign,next.campaign) ||
             wcscmp(entry.native.title,next.title) || entry.native.chapter!=next.chapter){
        entry.conflict=true;
    }
}
inline bool scan(Sheet& sheet,Manager* mgr,Symbols* keys,Report& report){
    static PendingMode rows[1024];
    int n=indexRows(sheet,rows,true);
    report.count=sheet.count;
    report.state="ok";
    for(unsigned i=0;i<sheet.count;i++){
        auto& row=sheet.rows[i];
        auto& entry=report.rows[i];
        entry={};
        if(!row.live)continue;
        entry.live=true;
        wcscpy_s(entry.raw,row.raw);
        wcscpy_s(entry.label,row.map);
    }
    const Fields fields(keys);
    const int mode=keys->symbol("mode",false);
    collect(mgr,keys,rows,n,[&](PendingMode& p,KV* game,int priority){
        record(report.rows[p.index],fields.read(game),priority);
        recordMode(p,game,priority,mode);
    });
    return applyModes(sheet,rows,n);
}
inline const char* compare(const Entry& entry){
    if(!entry.priority)return "unmatched";
    if(entry.conflict)return "ambiguous";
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
inline Report pending{};
inline bool waiting=false;
inline bool capture(Sheet& sheet,unsigned version,unsigned pass){
    static Report report{};
    wcscpy_s(report.stamp,sheet.stamp);
    report.version=version;
    report.pass=pass;
    report.count=0;
    report.state="unavailable";
    bool changed=false;
    if(!disabled){
        __try{
            Manager* mgr;Symbols* keys;
            if(interfaces(mgr,keys))changed=scan(sheet,mgr,keys,report);
        }__except(EXCEPTION_EXECUTE_HANDLER){
            disabled=true;
            report.count=0;
            report.state="read_error";
        }
    }
    AcquireSRWLockExclusive(&lock);
    pending=report;
    waiting=true;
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
        if(dots>=3 || *p==':'){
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
        if(entry.conflict){++ambiguous;continue;}
        if(*entry.native.title)++titles;
        if(entry.native.chapter)++chapters;
    }
    fputs("\xef\xbb\xbf" "stamp\tversion\tpass\tstate\tlive\tmatched\tambiguous\ttitles\tchapters\n",file);
    // The helper writes MM-dd HH:mm:ss. Keep the colons in the timestamp.
    if(wcslen(report.stamp)==14 && wcsspn(report.stamp,L"0123456789- :")==14 &&
       report.stamp[2]==L'-' && report.stamp[5]==L' ' && report.stamp[8]==L':' && report.stamp[11]==L':')
        fprintf(file,"%ls",report.stamp);
    fprintf(file,"\t%u\t%u\t%s\t%u\t%u\t%u\t%u\t%u\n",report.version,report.pass,report.state,live,matched,ambiguous,titles,chapters);
    fputs("row\tmatch\tcomparison\traw\tf4_label\tcampaign\tdisplay_title\tchapter\n",file);
    const char* source[]={"none","local","connect","online"};
    for(unsigned i=0;i<report.count;i++){
        const auto& entry=report.rows[i];
        if(!entry.live)continue;
        fprintf(file,"%u\t%s\t%s\t",i+1,source[entry.priority],compare(entry));
        writeField(file,entry.raw);
        fputc('\t',file);writeField(file,entry.label);
        if(entry.conflict){fputs("\t\t\t\n",file);continue;}
        fputc('\t',file);writeField(file,entry.native.campaign);
        fputc('\t',file);writeField(file,entry.native.title);
        fputc('\t',file);
        if(entry.native.chapter)fprintf(file,"%d",entry.native.chapter);
        fputc('\n',file);
    }
    bool ok=!ferror(file);
    return fclose(file)==0 && ok && MoveFileExW(temporary,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline void pump(){
    static Report output{};
    AcquireSRWLockExclusive(&lock);
    bool ready=waiting;
    if(ready){output=pending;waiting=false;}
    ReleaseSRWLockExclusive(&lock);
    if(ready)write(output,mapComparePath);
}
}}
