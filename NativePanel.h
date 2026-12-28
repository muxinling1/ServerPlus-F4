#pragma once
#include "NativeSnapshot.h"
#include <ctime>
#include "GroupMaps.h"
#ifdef SERVER_PLUS_MAP_COMPARE
#include "MapCompare.h"
#endif
namespace ServerPlus {
constexpr int openId=598, backId=597, prevId=596, nextId=595, reloadId=594;
constexpr int listId=593,autoId=592,joinId=591;
constexpr int addonId=590,waitJoinId=589;
constexpr int copyId=587;
constexpr int modeId=570,modeChoiceId=571,unknownChoice=8;
constexpr int recentId=567,infoId=568,offlineId=569;
constexpr int headWidth=228, gap=24, lastButtonX=28+3*(headWidth+gap);
constexpr int perPage=8, rowId=770,starId=781;
constexpr int searchId=560,clearId=561,onlyId=562,fullId=563,emptyId=564,playersId=565,pingId=566;
constexpr int updateMapsId=559;
static_assert(4*headWidth+3*gap==984,"server hub width");
struct Panel {
    bool active=false,choosingMode=false;
    int modeFilter=0;
    DWORD modeStart=0;
    unsigned modePass=0;
    DWORD selectionStart=0;
    unsigned selectionPass=0;
    unsigned selectionVersion=0;
    Endpoint selectionTarget=0;
    bool selectionDue(DWORD now){
        if(!selectionTarget)return false;
        if(selectionVersion!=version || !liveSelection() || selectionTarget!=key(sheet.rows[selected])){
            selectionTarget=0;
            return false;
        }
        if(!active || phase!=Ready || version!=revision.load() || now-selectionStart<(selectionPass?2500u:500u))return false;
        if(++selectionPass==2)selectionTarget=0;
        return true;
    }
    wchar_t modeLabel[32]{};
    int page=0,selected=-1;
    unsigned version=0;
    int interval=0,observed=-1;
    DWORD lastFull=0;
    unsigned selectedIp=0;
    unsigned short selectedPort=0;
    bool recentOnly=false,serverInfo=false,recording=false;
    unsigned recentRevision=~0u;
    struct Visit { Endpoint endpoint; unsigned long long when; };
    Visit visits[10]{};
    int visitCount=0;
    LONG ticket=0;
    Endpoint pendingKey=0;
    Endpoint joinTarget=0;
    Endpoint detailTarget=0;
    unsigned detailVersion=0;
    LONG mapRevision=0,mapState=0;
    bool joinPressed=false;
    unsigned pendingVersion=0;
    int ruleMode=0,ruleDifficulty=0;
    DWORD ruleStart=0;
    bool waiting=false;
    unsigned attempts=0;
    wchar_t address[64]{},rules[96]{},clients[96]{},access[80]{},played[96]{},activity[64]{};
    static const wchar_t* modeName(int i){
        static const wchar_t* names[]={L"模式未知",L"战役",L"对抗",L"写实",L"生存",L"清道夫",L"写实对抗",L"突变"};
        return names[i>0 && i<8?i:0];
    }
    static const wchar_t* difficultyName(int i){
        static const wchar_t* names[]={L"难度未知",L"简单",L"中等",L"困难",L"专家"};
        return names[i>0 && i<5?i:0];
    }
    static void formatAddress(const Row& r,wchar_t (&out)[64]){
        swprintf_s(out,L"%u.%u.%u.%u:%u",r.ip>>24,(r.ip>>16)&255,(r.ip>>8)&255,r.ip&255,unsigned(r.port));
    }
    int rank(Endpoint k)const{
        for(int i=0;i<visitCount;i++)if(visits[i].endpoint==k)return i;
        return 10;
    }
    template<class Record> bool history(const Record* items,int length,bool enabled,unsigned sourceRevision){
        if(sourceRevision==recentRevision && enabled==recording)return false;
        recentRevision=sourceRevision;
        Visit next[10]{};
        int n=0;
        for(int i=0;enabled && i<length && i<10;i++){
            unsigned a,b,c,d,p;char trailing;
            if(sscanf_s(items[i].address,"%3u.%3u.%3u.%3u:%5u%c",&a,&b,&c,&d,&p,&trailing,1u)!=5 ||
                a>255||b>255||c>255||d>255||!p||p>65535)continue;
            next[n++]={((Endpoint((a<<24)|(b<<16)|(c<<8)|d))<<16)|p,items[i].visited};
        }
        if(recording==enabled && n==visitCount && !memcmp(next,visits,sizeof(next)))return false;
        recording=enabled;visitCount=n;memcpy(visits,next,sizeof(next));
        if(recentOnly)rebuild();
        return true;
    }
    template<size_t N> void formatRules(wchar_t (&out)[N],const Row& r) const{
        bool current=r.live && (phase==Ready || busy()) && pendingKey==key(r) && pendingVersion==version;
        int mode=current && ruleMode?ruleMode:r.mode;
        if(!r.live){wcscpy_s(out,sheet.magic==cachedMagic?L"上次地图  -  待刷新":L"未响应");return;}
        if(mode==2 || mode==4 || mode==5 || mode==6 || mode==7){
            wcscpy_s(out,modeName(mode));return;
        }
        const wchar_t* status=busy()?L"正在刷新":current && waiting?L"查询中":L"难度未知";
        if(current && ruleDifficulty && !waiting)status=difficultyName(ruleDifficulty);
        swprintf_s(out,L"%s  -  %s",modeName(mode),status);
    }
    bool ruleTick(){
        auto v=preview.mapped.load();
        if(!v)return false;
        if(busy() && active && selected>=0 && pendingKey && pendingKey==key(sheet.rows[selected]) && pendingVersion==version)
            return false;
        Endpoint want=active && selected>=0 && sheet.rows[selected].live && phase==Ready?key(sheet.rows[selected]):0;
        if(want!=pendingKey || version!=pendingVersion){
            InterlockedExchange(&v->ruleRequest,0);
            pendingKey=want;pendingVersion=version;ruleMode=ruleDifficulty=0;
            attempts=0;waiting=want!=0;ruleStart=GetTickCount();
            if(want){
                ticket=ticket==LONG_MAX?1:ticket+1;
                v->ip=LONG(selectedIp);v->port=selectedPort;
                InterlockedExchange(&v->ruleRequest,ticket);
            }
            return true;
        }
        if(!want || ruleDifficulty || (ruleMode && ruleMode!=1 && ruleMode!=3 && !waiting))return false;
        static const DWORD times[]={200,1200,4100,9000};
        DWORD age=GetTickCount()-ruleStart;
        if(age<times[0])return false;
        if(attempts<4 && age>=times[attempts]){
            ++attempts;
            auto info=GroupLevel::safeRead(sheet.rows[selected]);
            if(info.valid())ruleMode=info.mode;
            if(info.valid() && (info.difficulty || (info.mode!=1 && info.mode!=3))){
                InterlockedExchange(&v->ruleRequest,0);
                ruleMode=info.mode;ruleDifficulty=info.difficulty;
                waiting=false;return true;
            }
        }
        if(!waiting)return false;
        if(v->ruleReply==ticket){
            MemoryBarrier();
            if(!ruleMode)ruleMode=sheet.rows[selected].mode?sheet.rows[selected].mode:v->mode;
            ruleDifficulty=(!v->mode || v->mode==ruleMode)?v->difficulty:0;
            waiting=false;return true;
        }
        if(GetTickCount()-ruleStart>5500){waiting=false;return true;}
        return false;
    }
    Sheet sheet{};
    GroupHint groupMaps[1024]{};
    Favorites stars{};
    bool gotStars=false,only=false,hideOffline=false,hideFull=false,hideEmpty=false,descending=false,doubleJoin=false;
    int sortBy=0,count=0,ordered=0,view[1024]{},order[1024]{};
    Endpoint stable[1024]{},lastKey=0;
    DWORD lastTime=0;
    POINT lastPoint{};
    int wheelDelta=0;
    wchar_t query[64]{},searchLabel[88]{};
    static Endpoint key(const Row& r){return (Endpoint(r.ip)<<16)|r.port;}
    static int number(const wchar_t* p){return _wtoi(p);}
    static bool playerCount(const Row& r,int& players,int& capacity){
        wchar_t extra;
        return swscanf_s(r.players,L"%d / %d %lc",&players,&capacity,&extra,1u)==2 &&
            players>=0 && capacity>0;
    }
    bool matches(const Row& r)const{
        if(modeFilter && (!r.live || sheet.magic==cachedMagic || (modeFilter==unknownChoice?r.mode!=0:r.mode!=modeFilter)))return false;
        if(recentOnly && rank(key(r))==10)return false;
        if(hideOffline && !r.live && sheet.magic!=cachedMagic)return false;
        if(only && !stars.contains(key(r)))return false;
        if(r.live && (hideFull||hideEmpty)){
            int n,capacity;
            if(playerCount(r,n,capacity)){
                if((hideEmpty && n==0) || (hideFull && n>=capacity))return false;
            }
        }
        if(!*query)return true;
        auto has=[&](const wchar_t* s){return FindNLSStringEx(LOCALE_NAME_INVARIANT,FIND_FROMSTART|NORM_IGNORECASE,s,-1,query,-1,nullptr,nullptr,nullptr,0)>=0;};
        wchar_t endpoint[64];formatAddress(r,endpoint);
        const auto& hint=groupMaps[&r-sheet.rows];
        return has(r.name)||has(r.map)||has(r.raw)||has(hint.title)||has(hint.campaign)||has(endpoint)||has(modeName(r.mode));
    }
    void clearSelection(){
        if(pendingKey){
            auto v=preview.mapped.load();
            if(v)InterlockedExchange(&v->ruleRequest,0);
        }
        joinTarget=0;joinPressed=false;detailTarget=0;
        selected=-1;selectedIp=0;selectedPort=0;lastKey=0;
        pendingKey=0;waiting=false;ruleMode=ruleDifficulty=0;
    }
    void rebuild(bool sort=false,bool reset=false){
        lastKey=0;doubleJoin=false;
        if(reset){page=0;clearSelection();}
        bool used[1024]{};int n=0;
        for(int k=0;k<ordered;k++)for(unsigned i=0;i<sheet.count;i++){
            if(!used[i] && stable[k]==key(sheet.rows[i])){used[i]=true;order[n++]=i;break;}
        }
        for(unsigned i=0;i<sheet.count;i++)if(!used[i])order[n++]=i;
        std::stable_sort(order,order+n,[&](int a,int b){
            const Row& l=sheet.rows[a];const Row& r=sheet.rows[b];
            bool ls=stars.contains(key(l)),rs=stars.contains(key(r));
            if(ls!=rs)return ls;
            if(!sort || !sortBy)return false;
            if(l.live!=r.live)return l.live>r.live;
            int x=number(sortBy==playersId?l.players:l.ping),y=number(sortBy==playersId?r.players:r.ping);
            return descending?x>y:x<y;
        });
        ordered=n;count=0;selected=-1;
        for(int k=0;k<n;k++)stable[k]=key(sheet.rows[order[k]]);
        if(recentOnly)std::stable_sort(order,order+n,[&](int a,int b){
            return rank(key(sheet.rows[a]))<rank(key(sheet.rows[b]));
        });
        // Partition the visible order only. Recovery restores the saved order.
        std::stable_partition(order,order+n,[&](int i){return sheet.rows[i].misses<3;});
        for(int k=0;k<n;k++){
            int i=order[k];const auto& r=sheet.rows[i];
            if(!matches(r))continue;
            if(r.ip==selectedIp && r.port==selectedPort){selected=i;page=count/perPage;}
            view[count++]=i;
        }
        if(selected<0)clearSelection();
        if(page>=pages())page=pages()-1;
    }
    bool rightDown=false;
    int rightPressed=0;
    bool sortClick(bool down,int hit){
        // Match the native left-click rule: press and release on the same button.
        if(!active || choosingMode || !sortBy || hit!=sortBy)hit=0;
        if(down){
            if(!rightDown)rightPressed=hit;
            rightDown=true;
            return false;
        }
        bool clear=rightDown && hit && rightPressed==hit;
        rightDown=false;rightPressed=0;
        if(!clear)return false;
        // stable[] contains the sorted order. Rebuild from the current snapshot.
        sortBy=0;descending=false;ordered=0;
        rebuild();
        return true;
    }
    void setQuery(const wchar_t* s){wcsncpy_s(query,s,_TRUNCATE);rebuild(false,true);}
    bool wheel(int delta){
        if(!active || !delta)return false;
        wheelDelta+=delta;
        int steps=wheelDelta/WHEEL_DELTA;wheelDelta%=WHEEL_DELTA;
        if(!steps)return false;
        int dest=page-steps;if(dest<0)dest=0;if(dest>=pages())dest=pages()-1;
        if(dest==page)return false;
        page=dest;clearSelection();return true;
    }
    wchar_t caption[96]{},detail[256]{};
    wchar_t creator[112]{},origin[96]{},rawName[80]{};
    unsigned copiedSerial=0;
    DWORD copiedAt=0;
    bool copied=false;
    void publishCandidates(){
        auto view=preview.mapped.load();
        if(!view)return;
        auto& batch=view->batch;
        LONG stamp=(batch.revision&~1)+2;
        InterlockedExchange(&batch.revision,stamp-1);
        LONG count=0;
        for(unsigned i=0;i<sheet.count && i<1024;i++){
            if(!sheet.rows[i].live || !*groupMaps[i].page.url)continue;
            auto& row=batch.rows[count++];
            row.hint=groupMaps[i];
            wcscpy_s(row.raw,sheet.rows[i].raw);
        }
        batch.count=count;
        InterlockedExchange(&batch.revision,stamp);
    }
    bool previewTick(){
        Endpoint target=selected>=0?key(sheet.rows[selected]):0;
        bool refresh=target!=detailTarget || detailVersion!=version;
        detailTarget=target;detailVersion=version;
        bool changed=selected>=0?preview.select(sheet.rows[selected].raw,refresh,groupMaps[selected])
                                :preview.select(L"",refresh);
        bool updated=ruleTick();
        if(selected>=0 && ruleMode>0 && ruleMode<8 && !sheet.rows[selected].mode &&
           pendingKey==key(sheet.rows[selected]) && pendingVersion==version && phase==Ready){
            sheet.rows[selected].mode=static_cast<unsigned char>(ruleMode);
            if(modeFilter || *query)rebuild();
            return true;
        }
        return updated || changed;
    }
    bool hasDetails() const{
        return selected>=0 && detailVersion==version && detailTarget==key(sheet.rows[selected]) &&
            preview.info.title[0] && !wcscmp(preview.current,sheet.rows[selected].raw) &&
            !memcmp(&preview.group,&groupMaps[selected],sizeof(GroupHint));
    }
    int pages() const {return count?(count+perPage-1)/perPage:1;}
    bool updateLabels(bool fresh){
        auto view=preview.mapped.load();
        if(!view)return false;
        auto& data=view->catalog;
        LONG state=data.request!=data.ack?1:data.status;
        if(state==1 && !busy() && !bridge.running.load())state=3;
        bool changed=state!=mapState;
        mapState=state;
        LONG stamp=data.revision;
        if(!stamp || stamp%2 || (!fresh && stamp==mapRevision))return changed;
        LONG size=data.count;
        if(size<0 || size>1024)return changed;
        static CatalogLabel labels[1024];
        MemoryBarrier();
        memcpy(labels,data.rows,sizeof(CatalogLabel)*size);
        MemoryBarrier();
        if(data.revision!=stamp)return changed;
        for(int i=0;i<size;i++){
            auto& label=labels[i];
            if(!clean(label.raw) || !clean(label.label))continue;
            for(auto& ch:label.label){if(!ch)break;if(ch==L'·')ch=L'-';}
            for(unsigned j=0;j<sheet.count;j++){
                auto& row=sheet.rows[j];
                if(!_wcsicmp(row.raw,label.raw))wcscpy_s(row.map,label.label);
            }
        }
        if(!fresh && stamp!=mapRevision)detailTarget=0;
        mapRevision=stamp;
        return true;
    }
    bool sync(){
        int state=phase.load();
        bool changed=observed!=state;
        if(state==Failed || state==Idle)joinTarget=0;
        int saved=setting.seconds.load();
        if(saved>=0 && saved!=interval){interval=saved;changed=true;}
        observed=state;
        bool load=!gotStars && favorites.loaded.load();
        if(load){stars=favorites.state;gotStars=true;}
        bool fresh=takeSnapshot(sheet,version);
        bool mapsChanged=updateLabels(fresh);
        if(fresh){modeStart=GetTickCount();modePass=0;memset(groupMaps,0,sizeof(groupMaps));}
        // One pass per snapshot plus two bounded retries for late native entries.
        static const DWORD delays[]={0,1500,6000};
        bool enriched=false;
        if(active && state==Ready && sheet.magic!=cachedMagic && modePass<3 && GetTickCount()-modeStart>=delays[modePass]){
            ++modePass;
#ifdef SERVER_PLUS_MAP_COMPARE
            if(version==revision.load())enriched=MapCompare::capture(sheet,version,modePass,-1,groupMaps);
#else
            if(version==revision.load())enriched=GroupLevel::supplementMaps(sheet,groupMaps);
#endif
        }
        if(fresh || enriched)publishCandidates();
        if(fresh || load || (enriched && (modeFilter || *query)) || (mapsChanged && *query)){
            rebuild();
            if(!liveSelection())joinTarget=0;
            return true;
        }
        if(selectionDue(GetTickCount())){
#ifdef SERVER_PLUS_MAP_COMPARE
            bool updated=MapCompare::capture(sheet,version,3+selectionPass,selected,groupMaps,hasDetails());
#else
            bool updated=GroupLevel::supplementMaps(sheet,groupMaps,selected);
#endif
            if(updated){
                publishCandidates();
                if(*query)rebuild();
                return true;
            }
        }
        if(enriched)return true;
        return changed || mapsChanged;
    }
    bool liveSelection() const {
        return selected>=0 && selected<int(sheet.count) && sheet.magic!=cachedMagic &&
            sheet.rows[selected].live && sheet.rows[selected].ip==selectedIp && sheet.rows[selected].port==selectedPort;
    }
    bool canJoin() const {
        // Ready may precede the next UI frame. Never connect using the previous list.
        return phase==Ready && version==revision.load() && liveSelection() &&
            (!joinTarget || joinTarget==key(sheet.rows[selected])) &&
            GetTickCount()-completed.load()<120000;
    }
    bool connectCommand(char (&cmd)[64]) const {
        if(!canJoin())return false;
        sprintf_s(cmd,"connect %u.%u.%u.%u:%u",selectedIp>>24,(selectedIp>>16)&255,
            (selectedIp>>8)&255,selectedIp&255,unsigned(selectedPort));
        return true;
    }
    void tick(DWORD now){
        if(!active || !interval || busy())return;
        DWORD wait=phase==Failed?65000u:DWORD(interval)*1000;
        if(now-completed.load()>=wait){
            bool full=now-lastFull>=300000;
            if(request(full) && full)lastFull=now;
        }
    }
    bool dispatch(int panel,int action,bool mouse=false,DWORD nowClick=0,POINT point={}){
        doubleJoin=false;joinPressed=false;
        if(action<rowId||action>=rowId+perPage)lastKey=0;
        if(panel!=5 || action==13 || action==209 || action==217){active=false;clearSelection();return false;}
        if(action==openId){
            rightDown=false;rightPressed=0;
            active=true;choosingMode=false;page=0;clearSelection();wheelDelta=0;
            DWORD now=GetTickCount();
            bool full=!version || now-lastFull>=300000;
            if((full || now-completed.load()>10000) && request(full) && full)lastFull=now;
            return true;
        }
        if(!active)return false;
        if(action==modeId){choosingMode=!choosingMode;return true;}
        if(action>=modeChoiceId && action<=modeChoiceId+unknownChoice){
            if(choosingMode){
                choosingMode=false;
                int choice=action-modeChoiceId;
                if(modeFilter!=choice){modeFilter=choice;rebuild(false,true);}
            }
            return true;
        }
        choosingMode=false;
        if(action==searchId)return true;
        if(action==clearId){modeFilter=0;only=hideOffline=hideEmpty=hideFull=recentOnly=false;setQuery(L"");return true;}
        if(action==offlineId){hideOffline=!hideOffline;rebuild();return true;}
        if(action==recentId){recentOnly=!recentOnly;rebuild(false,true);return true;}
        if(action==infoId){serverInfo=!serverInfo;return true;}
        if(action==onlyId||action==fullId||action==emptyId){
            bool& flag=action==onlyId?only:action==fullId?hideFull:hideEmpty;
            flag=!flag;rebuild(false,true);return true;
        }
        if(action==playersId||action==pingId){
            recentOnly=false;
            descending=sortBy==action?!descending:action==playersId;
            sortBy=action;rebuild(true,true);return true;
        }
        if(action>=starId && action<starId+perPage){
            int at=page*perPage+action-starId;
            if(gotStars && at<count){
                Endpoint k=key(sheet.rows[view[at]]);
                if(stars.toggle(k)){
                    if(!favorites.update(stars))stars.toggle(k);
                    rebuild();
                }
            }
            return true;
        }
        if(action==backId){active=false;clearSelection();return true;}
        if(action==updateMapsId){
            auto view=preview.mapped.load();
            if(view && (view->catalog.status!=1 || !bridge.running.load()) &&
               view->catalog.request==view->catalog.ack){
                InterlockedIncrement(&view->catalog.request);
                mapState=1;
            }
            if(!busy() && !bridge.running.load())request(false);
            return true;
        }
        if(action==autoId){interval=interval==0?30:interval==30?60:0;setting.seconds=interval;return true;}
        if(action==reloadId || action==listId){
            if(request(action==listId) && action==listId)lastFull=GetTickCount();
            return true;
        }
        if(action==joinId || action==waitJoinId){
            if(busy() && liveSelection())joinTarget=key(sheet.rows[selected]);
            else if(action==joinId && canJoin())joinPressed=true;
            return true;
        }
        if(action==addonId || action==copyId)return true;
        if(action==prevId || action==nextId){
            page=(page+(action==nextId?1:pages()-1))%pages();clearSelection();return true;
        }
        if(action>=rowId && action<rowId+22){
            int at=page*perPage+action-rowId;
            if(action<rowId+perPage && at<count){
                selected=view[at];selectedIp=sheet.rows[selected].ip;selectedPort=sheet.rows[selected].port;
                Endpoint k=key(sheet.rows[selected]);
                if(liveSelection() && phase==Ready && version==revision.load()){
                    selectionTarget=k;
                    selectionVersion=version;
                    selectionStart=GetTickCount();
                    selectionPass=0;
                }
                if(joinTarget!=k)joinTarget=0;
                doubleJoin=!joinTarget && mouse && lastKey==k && nowClick-lastTime<=GetDoubleClickTime() &&
                    abs(point.x-lastPoint.x)<=GetSystemMetrics(SM_CXDOUBLECLK) &&
                    abs(point.y-lastPoint.y)<=GetSystemMetrics(SM_CYDOUBLECLK) && canJoin();
                lastKey=mouse && !doubleJoin && canJoin()?k:0;lastTime=nowClick;lastPoint=point;
            }
            return true;
        }
        return false;
    }
    template<class Scale,class Button,class Text,class Picture>
    bool draw(int x,int y,Scale u,Button button,Text text,Picture picture){
        if(!active){
            button(x+u(lastButtonX),y+u(96),u(headWidth),openId,L"增强服务器列表");
            return false;
        }
        auto btn=[&](int a,int b,int w,int id,const wchar_t* title){button(x+u(a),y+u(b),u(w),id,title);};
        auto label=[&](int a,int b,int w,const wchar_t* title,COLORREF color=RGB(180,188,197)){
            text(x+u(a),y+u(b),title,u(w),color);
        };
        btn(28,96,76,backId,L"返回");
        btn(112,96,112,reloadId,L"刷新状态");
        btn(232,96,112,listId,L"重查名单");
        btn(352,96,128,autoId,interval==0?L"自动：关":interval==30?L"自动：30 秒":L"自动：60 秒");
        const wchar_t* chosen=modeFilter==0?L"全部":modeFilter==unknownChoice?L"未知":modeName(modeFilter);
        swprintf_s(modeLabel,L"模式：%s",chosen);
        btn(488,96,134,modeId,choosingMode?L"收起模式":modeLabel);
        btn(630,96,132,offlineId,hideOffline?L"显示未响应":L"隐藏未响应");
        const wchar_t* mapAction=mapState==1?L"更新中…":mapState==2?L"地图已更新":
            mapState==3?L"重试更新":mapState==4?L"继续更新":mapState==5?L"部分更新":L"更新地图";
        btn(770,96,112,updateMapsId,mapAction);
        if(sheet.magic==cachedMagic)swprintf_s(caption,phase==Failed?L"缓存 %u台 失败":L"缓存 %u台",sheet.count);
        else if(!busy() && phase==Ready)
            swprintf_s(caption,L"%u台 %s",sheet.count,wcslen(sheet.stamp)==14?sheet.stamp+6:sheet.stamp);
        else if(busy())swprintf_s(caption,L"查询中 %u台",sheet.count);
        else if(phase==Failed)swprintf_s(caption,L"查询失败 (%d)",errorCode.load());
        label(890,104,122,caption);
        if(choosingMode){
            for(int choice=0;choice<=unknownChoice;choice++){
                const wchar_t* title=choice==0?L"全部":choice==unknownChoice?L"未知":modeName(choice);
                btn(28+110*choice,135,104,modeChoiceId+choice,title);
            }
        }else{
            swprintf_s(searchLabel,L"搜索  %s",*query?query:L"服务器 / 地图");
            btn(28,135,180,searchId,searchLabel);btn(212,135,72,clearId,L"重置");
            btn(288,135,98,recentId,recentOnly?L"最近 ✓":L"最近");
            btn(392,135,106,onlyId,only?L"仅收藏 ✓":L"仅收藏");
            btn(504,135,124,fullId,hideFull?L"隐藏满服 ✓":L"隐藏满服");
            btn(634,135,124,emptyId,hideEmpty?L"隐藏空服 ✓":L"隐藏空服");
            btn(764,135,116,playersId,sortBy==playersId?(descending?L"人数 ↓":L"人数 ↑"):L"人数");
            btn(886,135,126,pingId,sortBy==pingId?(descending?L"延迟 ↓":L"延迟 ↑"):L"延迟");
        }
        if(!count && modeFilter && sheet.magic==cachedMagic)label(48,222,630,L"等待实时名单确认游戏模式。");
        else if(!count && !busy())label(48,222,630,recentOnly&&!recording?L"请在服务器中心开启服务器记录。":recentOnly?L"当前结果中没有最近游玩的服务器。":sheet.count?L"没有匹配的服务器，请调整筛选或重置。":L"未取得服务器数据，请稍后重查名单。");
        for(int i=0;i<perPage;i++){
            int at=page*perPage+i;
            if(at>=count)break;
            int index=view[at];
            const auto& r=sheet.rows[index];
            int top=181+i*40;
            btn(28,top,50,starId+i,stars.contains(key(r))?L"★":L"☆");
            btn(82,top,624,rowId+i,L"");
            if(index==selected)label(84,top+8,16,L"›");
            label(100,top+8,181,r.name);
            label(286,top+8,65,sheet.magic==cachedMagic?L"待刷新":!r.live?L"—":r.mode?modeName(r.mode):L"未知");
            wchar_t mapText[160]{};
            label(356,top+8,179,GroupLevel::mapLabel(r,groupMaps[index],mapText));
            int players,capacity;
            bool full=r.live && playerCount(r,players,capacity) && players>=capacity;
            label(542,top+8,78,sheet.magic==cachedMagic?L"—":r.players,full?RGB(255,190,145):RGB(180,188,197));
            label(625,top+8,79,sheet.magic==cachedMagic?L"待刷新":r.ping);
        }
        if(selected<0){
            label(736,204,266,L"地图详情");
            label(736,240,266,L"选择左侧服务器查看地图");
            label(736,269,266,L"单击查看  -  双击加入");
        }else if(serverInfo){
            const auto& r=sheet.rows[selected];
            formatAddress(r,address);
            formatRules(rules,r);
            if(sheet.magic==cachedMagic)wcscpy_s(clients,L"人数和延迟待刷新");
            else swprintf_s(clients,L"人数 %s   -   延迟 %s",r.players,r.ping);
            if(r.live)swprintf_s(access,L"%s   -   机器人 %u",r.password?L"需要密码":L"无需密码",unsigned(r.bots));
            else wcscpy_s(access,L"未获取连接信息");
            int pos=rank(key(r));tm local{};
            time_t stamp=pos<10?static_cast<time_t>(visits[pos].when):0;
            if(stamp>0 && stamp<32503680000LL && !localtime_s(&local,&stamp))
                swprintf_s(played,L"上次游玩  %02d-%02d %02d:%02d",local.tm_mon+1,local.tm_mday,local.tm_hour,local.tm_min);
            else wcscpy_s(played,recording?L"最近记录中未找到":L"游玩记录未开启");
            label(736,190,268,r.name);label(736,222,268,address);
            label(736,259,268,rules);label(736,292,268,clients);
            wchar_t mapText[160]{};
            label(736,325,268,access);label(736,359,268,GroupLevel::mapLabel(r,groupMaps[selected],mapText));
            label(736,390,268,r.raw);label(736,426,268,played);
            label(736,462,268,L"人数及机器人数由服务器报告");
        }else{
            const auto& r=sheet.rows[selected];const auto& m=preview.info;
            bool valid=hasDetails();
            bool pending=(!valid || m.state==1) && GetTickCount()-preview.since<22000;
            if(!valid || !picture(x+u(748),y+u(181),u(244),u(122)))
                label(808,235,182,pending?L"读取封面中…":L"暂无地图封面");
            formatRules(activity,r);
            wchar_t mapText[160]{};
            const wchar_t* title=valid?m.title:GroupLevel::mapLabel(r,groupMaps[selected],mapText);
            const wchar_t* chapter=valid && *m.chapter?m.chapter:r.raw;
            label(736,306,268,title);
            const bool hasChapter=*chapter && _wcsicmp(title,chapter);
            if(hasChapter)label(736,330,268,chapter);
            const auto english=preview.englishName;
            const bool hasEnglish=valid && *english && _wcsicmp(title,english) && _wcsicmp(chapter,english);
            if(hasEnglish)label(736,hasChapter?354:330,268,english);
            const int shift=hasEnglish && hasChapter?24:0;
            label(736,354+shift,268,activity);
            swprintf_s(creator,L"制作  %s",valid?m.author:L"—");
            swprintf_s(origin,L"来源  %s",valid?m.source:L"—");
            label(736,378+shift,268,creator);label(736,402+shift,268,origin);
            bool official=valid && !wcscmp(m.installed,L"游戏自带");
            if(!official)label(736,426+shift,268,valid?m.installed:L"等待本地检查");
            int linkY=hasEnglish && hasChapter?474:454;
            if(valid && validLink(m.url)){
                const wchar_t* action=wcsstr(m.url,L"gamemaps.com")?L"查看 GameMaps":
                    wcsstr(m.url,L"&l=english")?L"分包目录":wcsstr(m.source,L"合集")?L"查看合集":L"查看创意工坊";
                btn(736,linkY,162,addonId,action);
                bool feedback=copiedSerial==preview.serial && GetTickCount()-copiedAt<1800;
                btn(906,linkY,98,copyId,feedback?(copied?L"已复制":L"复制失败"):L"复制链接");
            }else if(valid && !official)label(736,462+shift,268,L"暂无可核对的链接");
        }
        btn(28,510,128,prevId,L"上一页");btn(166,510,128,nextId,L"下一页");
        if(selected>=0)swprintf_s(detail,L"第 %d / %d 页    %s",page+1,pages(),sheet.rows[selected].name);
        else swprintf_s(detail,L"第 %d / %d 页   -   匹配 %d 台   -   双击加入",page+1,pages(),count);
        if(favorites.failed)wcscpy_s(detail,L"收藏文件读写失败，请检查项目目录");
        if(setting.failed)wcscpy_s(detail,L"刷新设置未能保存");
        label(310,518,335,detail);
        if(selected>=0)btn(650,510,172,infoId,serverInfo?L"地图详情":L"服务器详情");
        if(canJoin())btn(832,510,180,joinId,joinTarget?L"确认加入":L"加入服务器");
        else if(busy() && liveSelection()){
            if(joinTarget)label(838,518,170,L"等待刷新确认");
            else btn(832,510,180,waitJoinId,L"加入服务器");
        }
        else if(phase==Failed && selected>=0)label(838,518,170,L"刷新失败，请重试");
        else label(838,518,170,selected<0?L"未选择":busy()?L"正在刷新":sheet.magic==cachedMagic?L"请先刷新":!sheet.rows[selected].live?L"未响应":L"请先刷新");
        return true;
    }
};
}
