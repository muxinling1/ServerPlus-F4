#include "NativePanel.h"
#include <cassert>
#include <utility>
#include <set>
#include <algorithm>
#include <iterator>
#include <vector>
#include <cstdio>

static void toolsTest(){
    using namespace ServerPlus;
    static Panel p;
    p.version=revision.load();
    p.active=true;p.gotStars=true;p.sheet.count=18;
    for(int i=0;i<18;i++){
        auto& r=p.sheet.rows[i];r.ip=0xc0000201+i;r.port=27015;r.live=1;
        wcscpy_s(r.raw,L"c2m1_highway");
        swprintf_s(r.name,L"Alpha 测试 %02d",i);
        wcscpy_s(r.map,i%2?L"死亡中心":L"黑色狂欢节");
        swprintf_s(r.players,L"%d / 18",i+1);
        swprintf_s(r.ping,L"%d ms",100-i*5);
    }
    wcscpy_s(p.sheet.rows[0].players,L"0 / 18");
    p.sheet.rows[1].mode=2;
    wcscpy_s(p.sheet.rows[1].raw,L"c1m1_hotel");
    p.rebuild();assert(p.count==18 && p.pages()==3);
    p.setQuery(L"对抗");assert(p.count==1 && p.view[0]==1);
    p.setQuery(L"c1m1_hotel");assert(p.count==1 && p.view[0]==1);
    p.setQuery(L"192.0.2.1:27015");assert(p.count==1 && p.view[0]==0);
    p.setQuery(L"");
    struct Record {const char* address;unsigned long long visited;};
    Record visits[]={{"192.0.2.4:27015",100},{"not-an-address",95},{"192.0.2.1:27015",80}};
    assert(p.history(visits,3,true,1));
    assert(!p.history(visits,3,true,1));
    p.dispatch(5,recentId);
    assert(p.count==2 && p.view[0]==3 && p.view[1]==0);
    p.dispatch(5,rowId);assert(p.selected==3);
    p.dispatch(5,infoId);assert(p.serverInfo);
    p.dispatch(5,infoId);assert(!p.serverInfo);
    assert(p.history(visits,3,false,2) && !p.count && p.selected<0);
    p.dispatch(5,clearId);assert(p.count==18);
    assert(!wcscmp(Panel::difficultyName(4),L"专家"));
    assert(!wcscmp(Panel::difficultyName(99),L"难度未知"));
    assert(!wcscmp(Panel::modeName(3),L"写实"));
    p.setQuery(L"死亡");assert(p.count==9);
    p.setQuery(L"alpha");assert(p.count==18);
    p.setQuery(L"no match");assert(p.count==0 && !p.canJoin());
    p.dispatch(5,clearId);p.dispatch(5,fullId);p.dispatch(5,emptyId);assert(p.count==16);
    p.dispatch(5,clearId);p.dispatch(5,pingId);assert(p.view[0]==17);
    p.dispatch(5,pingId);assert(p.view[0]==0);
    p.dispatch(5,playersId);assert(p.view[0]==17);
    auto first=p.view[0];wcscpy_s(p.sheet.rows[first].players,L"1 / 18");p.rebuild();
    assert(p.view[0]==first);
    assert(!p.wheel(-60));assert(p.wheel(-60) && p.page==1);
    assert(p.wheel(120) && p.page==0);
    p.dispatch(5,rowId);p.previewTick();
    wcscpy_s(preview.info.title,L"黑色狂欢节");preview.availability=MapAvailability::Installed;
    p.dispatch(5,rowId,true,1000,{10,10});assert(!p.doubleJoin);
    p.dispatch(5,rowId,true,1050,{10,10});assert(p.doubleJoin);
    p.dispatch(5,rowId,true,1200,{10,10});p.rebuild();
    p.dispatch(5,rowId,true,1250,{10,10});assert(!p.doubleJoin);
    p.wheel(-120);p.dispatch(5,rowId,true,1300,{10,10});assert(!p.doubleJoin);
    p.dispatch(5,rowId,false);assert(!p.doubleJoin);
    p.dispatch(5,rowId,true,1350,{10,10});p.dispatch(5,rowId+1,true,1400,{10,10});assert(!p.doubleJoin);
    p.dispatch(5,rowId+1,true,1450,{80,10});assert(!p.doubleJoin);
    p.sheet.rows[p.selected].live=0;
    p.dispatch(5,rowId+1,true,1500,{80,10});assert(!p.doubleJoin);
    p.dispatch(5,clearId);
    auto chosen=Panel::key(p.sheet.rows[p.view[4]]);
    assert(p.stars.toggle(chosen));p.rebuild();
    assert(Panel::key(p.sheet.rows[p.view[0]])==chosen);
    p.dispatch(5,onlyId);assert(p.count==1);
    static FavoriteStore sample,check;
    sample.state=p.stars;assert(sample.write(L"favorites-test.bin"));
    assert(check.load(L"favorites-test.bin") && check.state.contains(chosen));
    assert(check.state.toggle(chosen) && check.write(L"favorites-test.bin"));
    assert(sample.load(L"favorites-test.bin") && !sample.state.count);
    puts("PASS: search, filters, stable numeric sort, favorites, wheel and double-click safeguards");
}
int main(int argc,char** argv){
    using namespace ServerPlus;
    setting.seconds=0;
    RefreshSetting first,second;
    first.seconds=60;first.pump(L"interval-roundtrip.cfg");
    second.pump(L"interval-roundtrip.cfg");assert(second.seconds==60 && !second.failed);
    static Panel panel;
    assert(!panel.dispatch(0,openId));
    assert(!panel.dispatch(5,542));
    assert(panel.dispatch(5,openId));
    assert(panel.pages()==1 && panel.selected==-1);
    assert(panel.dispatch(5,rowId) && panel.selected==-1);
    assert(panel.dispatch(5,backId));
    auto run=[](){
        DWORD start=GetTickCount();
        while(busy() && GetTickCount()-start<43000){
            bridge.pump();
            if(busy() && published.magic==cachedMagic && !panel.version){
                assert(panel.sync() && panel.count>0);
                for(unsigned i=0;i<panel.sheet.count;i++){
                    const Row& r=panel.sheet.rows[i];
                    assert(!r.live && !r.misses && !*r.players && !*r.ping && !r.password && !r.bots);
                }
                printf("Cached first screen: %d rows, elapsed=%lu ms\n",panel.count,GetTickCount()-start);
                panel.active=true;panel.dispatch(5,rowId);assert(panel.selected>=0 && !panel.canJoin());
                panel.active=false;
            }
            Sleep(25);
        }
        printf("Query phase=%d error=%d elapsed=%lu ms\n",phase.load(),errorCode.load(),GetTickCount()-start);
        fflush(stdout);
        if(phase!=Ready){bridge.stop();exit(12);}
    };
    run();
    bool warmed=panel.sheet.magic==cachedMagic;
    auto oldIp=panel.selectedIp;auto oldPort=panel.selectedPort;
    assert(panel.sync() && panel.sheet.magic!=cachedMagic);
    if(warmed){
        bool found=false;
        for(unsigned i=0;i<panel.sheet.count;i++)if(panel.sheet.rows[i].ip==oldIp && panel.sheet.rows[i].port==oldPort)found=true;
        assert(found?(panel.selected>=0 && panel.selectedIp==oldIp && panel.selectedPort==oldPort):panel.selected<0);
        panel.clearSelection();
    }
    assert(!panel.sync());
    if(argc==2 && !strcmp(argv[1],"--warm")){
        bridge.stop();assert(warmed);puts("PASS: cached to live handover");return 0;
    }
    auto waitMap=[](const wchar_t* raw,bool needImage,DWORD timeout){
        DWORD start=GetTickCount();
        do{
            preview.select(raw);
            if(*preview.info.title && (!needImage || preview.shown))return true;
            Sleep(35);
        }while(GetTickCount()-start<timeout);
        return false;
    };
    assert(waitMap(L"c1m1_hotel",true,4000));
    assert(!wcscmp(preview.info.title,L"死亡中心") && !wcscmp(preview.info.chapter,L"旅馆"));
    assert(!wcscmp(preview.englishName,L"Dead Center - Hotel"));
    assert(preview.availability==MapAvailability::Installed);
    DWORD again=GetTickCount();
    preview.select(L"");
    assert(waitMap(L"c1m1_hotel",true,4000));
    printf("Repeat cover: %lu ms\n",GetTickCount()-again);
    assert(waitMap(L"毫不留情 [地铁]",true,4000));
    assert(!wcscmp(preview.info.chapter,L"地铁"));
    assert(waitMap(L"寂静时分 [5/5]",true,4000));
    assert(!wcscmp(preview.info.title,L"静寂时分"));
    assert(!wcscmp(preview.info.installed,L"游戏自带") && !*preview.info.url);
    assert(waitMap(L"广西-南宁 [4/6]",false,4000));
    assert(wcsstr(preview.info.url,L"/30514") && wcsstr(preview.info.author,L"HerobrineAce"));
    assert(waitMap(L"广州增城Lv7.3 [3/5]",false,4000) && wcsstr(preview.info.url,L"3732094355"));
    assert(waitMap(L"广州增城 v8.06 [3/5]",false,4000) && wcsstr(preview.info.url,L"2396847377"));
    assert(waitMap(L"血战太平洋 [2/4]",false,4000) && wcsstr(preview.info.url,L"3823565800"));
    assert(waitMap(L"广西南宁 [4/5]",false,4000) && !*preview.info.url);
    assert(preview.availability==MapAvailability::Unknown);
    puts("PASS: Nanning, Zengcheng versions, Bloody Pacific, wrong chapter total");
    assert(waitMap(L"白森林 [2/4]",false,4000));
    assert(wcscmp(preview.info.author,L"未提供") && validLink(preview.info.url));
    assert(preview.availability!=MapAvailability::Unknown &&
        !wcscmp(preview.info.installed,preview.availability==MapAvailability::Installed?
            L"本机已安装当前章节":L"本机未安装当前章节"));
    printf("White Forest: GameMaps=%d localMap=%d notFound=%d\n",wcsstr(preview.info.url,L"/16814")!=nullptr,
        !wcscmp(preview.info.installed,L"本机已安装当前章节"),!wcscmp(preview.info.installed,L"本机未安装当前章节"));
    printf("White Forest remote cover: %s\n",waitMap(L"白森林 [2/4]",true,20000)?"OK":"unavailable");
    assert(waitMap(L"白森林 [2/5]",false,2500) && !*preview.info.url);
    assert(waitMap(L"bioshockrapturelevel2final",false,2500));
    assert(validLink(preview.info.url) && wcsstr(preview.info.url,L"3802601062"));
    assert(!validLink(L"https://steamcommunity.com.evil.invalid/sharedfiles/filedetails/?id=1"));
    assert(!validLink(L"https://www.gamemaps.com/details/1&x=2"));
    assert(!validLink(L"file:///C:/test"));
    assert(waitMap(L"ssp_unlisted_check",false,3500));
    assert(!*preview.info.url && !preview.shown);
    assert(waitMap(L"c8m1_apartment",true,4000));
    assert(!wcscmp(preview.info.title,L"毫不留情"));
    bool remoteCover=waitMap(L"l4d2_bts02_station",true,24000);
    printf("Remote cover: %s\n",remoteCover?"OK":"unavailable");
    assert(validLink(preview.info.url) && wcsstr(preview.info.url,L"/6691"));
    assert(waitMap(L"c1m1_hotel",true,3500) && !*preview.info.url);
    preview.select(L"");assert(!preview.shown && !*preview.info.title);
    puts("PASS: preview IPC, local VTF, Workshop URL, unknown map, selection reset");
    fflush(stdout);
    // Slow remote previews can trigger a refresh when reopening the panel.
    if(GetTickCount()-completed.load()>8000){assert(request(false));run();assert(panel.sync());}
    printf("Real snapshot: %u servers, %d pages\n",panel.sheet.count,panel.pages());
    int modes[8]{};
    for(unsigned i=0;i<panel.sheet.count;++i)++modes[panel.sheet.rows[i].mode];
    printf("Tags: unknown=%d coop=%d versus=%d realism=%d other=%d\n",modes[0],modes[1],modes[2],modes[3],
        modes[4]+modes[5]+modes[6]+modes[7]);
    assert(panel.sheet.count>0 && panel.sheet.rows[0].name[0]);
    toolsTest();
    panel.stars.count=0;panel.ordered=0;panel.rebuild();
    auto raw=reinterpret_cast<const BYTE*>(&panel.sheet);
    assert(!accept(raw,71) && !accept(raw,72+panel.sheet.count*sizeof(Row)-1));
    static Sheet corrupt;
    corrupt.magic=0x44505353;corrupt.count=1025;
    assert(!accept(reinterpret_cast<const BYTE*>(&corrupt),72));
    corrupt.count=1;
    std::fill(std::begin(corrupt.rows[0].name),std::end(corrupt.rows[0].name),L'x');
    assert(!accept(reinterpret_cast<const BYTE*>(&corrupt),72+sizeof(Row)));
    assert(!panel.sync());
    for(auto size:{std::pair<int,int>{1280,720},{1920,1080},{2560,1440},{3440,1440},{3840,2160}}){
        float sx=(size.first-48.f)/1040,sy=(size.second-48.f)/600;
        float scale=sx<sy?sx:sy;
        auto u=[=](int n){return int(n*scale+.5f);};
        int ox=(size.first-u(1040))/2+u(16),oy=(size.second-u(600))/2;
        std::set<int> buttons;
        std::vector<RECT> rects;
        auto check=[&](int x,int y,int w){assert(x>=0 && y>=0 && x+w<=size.first && y+u(34)<=size.second);};
        auto button=[&](int x,int y,int w,int id,const wchar_t*){
            check(x,y,w);assert(buttons.insert(id).second);
            RECT here{x,y,x+w,y+u(34)},both{};
            for(const RECT& old:rects)assert(!IntersectRect(&both,&old,&here));
            rects.push_back(here);
        };
        auto text=[&](int x,int y,const wchar_t*,int w,COLORREF){check(x,y,w);};
        auto picture=[&](int x,int y,int w,int h){check(x,y,w);assert(y+h<=size.second);return true;};
        assert(!panel.draw(ox,oy,u,button,text,picture) && buttons.count(openId));
        assert(panel.dispatch(5,openId));int seen=0;
        assert(panel.dispatch(5,modeId));buttons.clear();rects.clear();
        assert(panel.draw(ox,oy,u,button,text,picture) && buttons.count(modeId) && !buttons.count(searchId));
        for(int k=0;k<=unknownChoice;k++)assert(buttons.count(modeChoiceId+k));
        assert(panel.dispatch(5,modeChoiceId) && !panel.choosingMode);
        for(int i=0;i<panel.pages();i++){
            assert(panel.page==i);buttons.clear();rects.clear();
            assert(panel.draw(ox,oy,u,button,text,picture));
            assert(buttons.count(backId) && buttons.count(prevId) && buttons.count(nextId) && buttons.count(reloadId));
            for(int j=0;j<perPage;j++)if(buttons.count(rowId+j)){
                assert(panel.dispatch(5,rowId+j));assert(panel.selected==panel.view[seen++]);
            }
            if(i==0){
                for(int pass=0;pass<2;pass++){
                    buttons.clear();rects.clear();
                    assert(panel.draw(ox,oy,u,button,text,picture));
                    assert(buttons.count(infoId) && buttons.count(joinId)==unsigned(panel.canJoin()));
                    assert(panel.dispatch(5,infoId));
                }
            }
            assert(panel.dispatch(5,nextId) && panel.selected==-1);
        }
        assert(seen==int(panel.sheet.count) && panel.page==0);
        assert(panel.dispatch(5,prevId) && panel.page==panel.pages()-1);
        assert(panel.dispatch(5,backId) && !panel.active);
    }
    for(int action:{13,209,217}){
        assert(panel.dispatch(5,openId));assert(!panel.dispatch(5,action) && !panel.active);
    }
    assert(!panel.dispatch(5,rowId));
    panel.dispatch(5,openId);panel.dispatch(5,rowId);
    for(int i=0;i<4 && i<panel.count;i++){
        panel.page=(panel.count*i/4)/perPage;
        panel.dispatch(5,rowId+(panel.count*i/4)%perPage);
        panel.ruleTick();
        assert(!panel.ruleMode && !panel.ruleDifficulty);
        DWORD startRules=GetTickCount();
        while(panel.waiting && GetTickCount()-startRules<6000){Sleep(50);panel.ruleTick();}
        assert(!panel.waiting && panel.ruleMode>=0 && panel.ruleMode<=7 && panel.ruleDifficulty>=0 && panel.ruleDifficulty<=4);
        printf("Selected server %d tag=%d mode=%d difficulty=%d reply=%d (0 = unavailable)\n",i,
            panel.sheet.rows[panel.selected].mode,panel.ruleMode,panel.ruleDifficulty,preview.mapped.load()->ruleReply==panel.ticket);
    }
    panel.page=0;
    panel.clearSelection();panel.ruleTick();assert(!panel.ruleMode && !panel.ruleDifficulty);
    panel.dispatch(5,rowId);
    char cmd[64]{};
    assert(panel.connectCommand(cmd));
    auto key=panel.selectedIp;auto port=panel.selectedPort;
    assert(panel.dispatch(5,autoId) && panel.interval==30);
    panel.tick(completed.load()+29999);assert(!busy());
    panel.tick(completed.load()+30000);assert(busy() && !panel.connectCommand(cmd));
    assert(panel.dispatch(5,waitJoinId) && panel.joinTarget && !panel.joinPressed);
    assert(!request(true));run();assert(!panel.canJoin());assert(panel.sync());
    assert(!panel.joinPressed && !panel.doubleJoin);
    if(panel.selected>=0 && panel.sheet.rows[panel.selected].live){
        assert(panel.joinTarget && panel.canJoin());
        assert(panel.dispatch(5,joinId) && panel.joinPressed);
    }
    assert(panel.selected==0 && panel.selectedIp==key && panel.selectedPort==port);
    if(panel.sheet.count>1){
        static Sheet swapped;
        swapped=panel.sheet;
        std::swap(swapped.rows[0],swapped.rows[1]);
        assert(accept(reinterpret_cast<const BYTE*>(&swapped),72+swapped.count*sizeof(Row)));
        assert(panel.sync() && panel.selected==0 && panel.sheet.rows[0].ip==key);
    }
    assert(panel.dispatch(5,listId) && busy());run();assert(panel.sync());
    assert(panel.selected==0 && panel.selectedIp==key && panel.selectedPort==port);
    panel.sheet.rows[0].live=0;assert(!panel.connectCommand(cmd));
    panel.sheet.rows[0].live=1;panel.selectedIp=panel.sheet.rows[0].ip=0xc0000201;
    panel.selectedPort=panel.sheet.rows[0].port=27015;
    if(panel.joinTarget)assert(!panel.connectCommand(cmd));
    panel.clearSelection();panel.dispatch(5,rowId);
    assert(!panel.joinTarget);
    assert(panel.connectCommand(cmd) && !strcmp(cmd,"connect 192.0.2.1:27015"));
    panel.dispatch(5,backId);panel.tick(completed.load()+60000);assert(!busy());
    bridge.stop();
    puts("PASS: protected snapshot, invalid input, 5 display sizes, all rows, button bounds, navigation and reset");
}

