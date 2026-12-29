#include "NativeSnapshot.h"
#include "GroupLevel.h"
static int readyLevel=0;
namespace ServerPlus { namespace GroupLevel {
inline Result offlineRead(const Row& row){
    Result r;
    if(readyLevel){r.mode=1;r.difficulty=readyLevel;}
    return r;
}
}}
#define safeRead offlineRead
#include "NativePanel.h"
#undef safeRead

#include <cassert>
#include <utility>
#include <set>
#include <algorithm>
#include <iterator>
#include <vector>
#include <cstdio>

static void writeSnapshotFixture(){
    using namespace ServerPlus;
    static Sheet fixture;
    fixture.magic=0x44505353;fixture.count=18;
    wcscpy_s(fixture.stamp,L"01-01 00:00:00");
    for(unsigned i=0;i<fixture.count;++i){
        auto& row=fixture.rows[i];
        row.ip=0xc0000201+i;row.port=27015;row.live=1;row.mode=1;
        swprintf_s(row.name,L"Offline fixture %u",i+1);
        wcscpy_s(row.map,L"死亡中心");wcscpy_s(row.raw,L"c1m1_hotel");
        wcscpy_s(row.players,L"2 / 8");wcscpy_s(row.ping,L"30 ms");
    }
    DATA_BLOB input{static_cast<DWORD>(offsetof(Sheet,rows)+fixture.count*sizeof(Row)),
        reinterpret_cast<BYTE*>(&fixture)},encrypted{};
    assert(CryptProtectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&encrypted));
    HANDLE file=CreateFileW(serverPlusFile,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(file!=INVALID_HANDLE_VALUE);
    DWORD written=0;
    BOOL ok=WriteFile(file,encrypted.pbData,encrypted.cbData,&written,nullptr);
    CloseHandle(file);
    LocalFree(encrypted.pbData);
    assert(ok && written==encrypted.cbData);
}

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
    {
        static Panel s;
        s.active=true;s.gotStars=true;s.sheet=p.sheet;
        s.sheet.rows[3].misses=3;s.sheet.rows[3].live=0;
        assert(s.stars.toggle(Panel::key(s.sheet.rows[7])));
        s.hideFull=true;s.setQuery(L"Alpha");
        int baseline[18]{},n=s.count;
        std::copy(s.view,s.view+n,baseline);
        assert(n==17 && baseline[0]==7 && baseline[n-1]==3);
        int before=command.load();
        for(int id:{playersId,pingId}){
            for(int clicks:{1,2}){
                for(int i=0;i<clicks;i++)s.dispatch(5,id);
                assert(s.sortBy==id && s.descending==((id==playersId)==(clicks==1)));
                int other=id==playersId?pingId:playersId;
                assert(!s.sortClick(true,other) && !s.sortClick(false,other));
                assert(!s.sortClick(true,id) && !s.sortClick(false,-1));
                assert(!s.sortClick(true,-1) && !s.sortClick(false,id));
                s.choosingMode=true;
                assert(!s.sortClick(true,id) && !s.sortClick(false,id));
                s.choosingMode=false;assert(s.sortBy==id);
                s.dispatch(5,rowId+1);int selected=s.selected;
                assert(!s.sortClick(true,id) && !s.sortClick(true,id) && s.sortClick(false,id));
                assert(!s.sortBy && !s.descending && s.hideFull && !wcscmp(s.query,L"Alpha"));
                assert(s.count==n && std::equal(baseline,baseline+n,s.view));
                assert(s.selected==selected && s.page==(std::find(baseline,baseline+n,selected)-baseline)/perPage);
                assert(!s.sortClick(true,id) && !s.sortClick(false,id));
            }
        }
        s.dispatch(5,playersId);s.sheet.rows[1].ip+=100;s.rebuild();
        assert(!s.sortClick(true,playersId) && s.sortClick(false,playersId));
        assert(s.view[2]==1 && s.view[0]==7 && s.view[n-1]==3 && command.load()==before);
        puts("PASS: right-click sort reset, both directions, wrong target, drag, filters, page, favorites and refreshed rows");
    }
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
ServerPlus::GroupLevel::Symbols::~Symbols(){}
static void joinTest(){
    using namespace ServerPlus;
    static PreviewMemory v{};
    preview.mapped.store(&v);
    {
        static Panel j;
        j.active=true;j.sheet.count=2;j.version=revision.load();
        for(int i=0;i<2;i++){
            Row& row=j.sheet.rows[i];row.ip=0xc0000201;row.port=27015+i;row.live=1;
            wcscpy_s(row.raw,L"c1m1_hotel");wcscpy_s(row.players,L"7 / 8");
        }
        j.rebuild();j.dispatch(5,rowId);
        char cmd[64]{};
        phase=Ready;completed=GetTickCount();
        auto reply=[&](MapAvailability availability){
            j.previewTick();
            wcscpy_s(v.info.title,L"死亡中心");
            v.availability=static_cast<ULONG>(availability);
            v.response=v.request;
            j.previewTick();
        };
        auto allowed=[&](bool full){
            assert(j.canJoin() && j.connectCommand(cmd));
            j.dispatch(5,joinId);assert(j.joinPressed);
            j.dispatch(5,rowId,true,100);j.dispatch(5,rowId,true,150);assert(j.doubleJoin);
            for(auto size:{std::pair<int,int>{1280,720},{1920,1080},{2560,1440},{3440,1440},{3840,2160}}){
                float scale=(std::min)((size.first-48.f)/1040,(size.second-48.f)/600);
                auto u=[=](int n){return int(n*scale+.5f);};
                bool registered=false,highlighted=false;
                j.draw(0,0,u,
                    [&](int x,int y,int width,int id,const wchar_t* title){
                        if(id==joinId)registered=x==u(832) && y==u(510) && width==u(180) && !wcscmp(title,L"加入服务器");
                    },
                    [&](int x,int y,const wchar_t*,int,COLORREF color){
                        if(x==u(542) && y==u(189))highlighted=color==RGB(255,190,145);
                    },[](int,int,int,int){return true;});
                assert(registered && highlighted==full);
            }
        };
        allowed(false);
        reply(MapAvailability::Unknown);allowed(false);
        reply(MapAvailability::Missing);allowed(false);
        wcscpy_s(v.info.url,L"https://steamcommunity.com/sharedfiles/filedetails/?id=3864388307");
        v.batch.split=1;
        wcscpy_s(v.info.chapter,L"第 1 章");
        wcscpy_s(v.englishName,L"Grand Valley: The Hidden Facility");
        j.previewTick();
        for(auto size:{std::pair<int,int>{1280,720},{1920,1080},{2560,1440},{3440,1440},{3840,2160}}){
            float scale=(std::min)((size.first-48.f)/1040,(size.second-48.f)/600);
            auto u=[=](int n){return int(n*scale+.5f);};
            std::vector<RECT> buttons;
            std::set<int> ids;
            j.draw(0,0,u,[&](int x,int y,int width,int id,const wchar_t* label){
                if(id==addonId)assert(!wcscmp(label,L"查看创意工坊"));
                RECT current{x,y,x+width,y+u(34)},overlap{};
                for(auto& other:buttons)assert(!IntersectRect(&overlap,&current,&other));
                buttons.push_back(current);
                assert(ids.insert(id).second);
            },[](int,int,const wchar_t*,int,COLORREF){},[](int,int,int,int){return true;});
            assert(ids.count(addonId) && ids.count(copyId) && ids.count(joinId));
        }
        puts("PASS: first package, copy and join buttons at five sizes");
        v.info={};v.englishName[0]=0;v.batch.split=0;
        reply(MapAvailability::Installed);allowed(false);
        auto& players=j.sheet.rows[0].players;
        for(auto count:{L"8 / 8",L"9 / 8"}){
            wcscpy_s(players,count);allowed(true);
        }
        wcscpy_s(players,L"0 / 0");allowed(false);
        wcscpy_s(players,L"7 / 8");
        phase=Queued;j.dispatch(5,joinId);
        assert(j.joinTarget && !j.joinPressed && !j.connectCommand(cmd));
        phase=Updating;j.dispatch(5,waitJoinId);
        assert(!j.joinPressed && !j.doubleJoin);
        j.dispatch(5,rowId+1);assert(!j.joinTarget && !j.hasDetails());
        reply(MapAvailability::Installed);
        j.dispatch(5,waitJoinId);phase=Failed;j.sync();
        assert(!j.joinTarget && !j.canJoin());
        phase=Updating;j.sheet.magic=cachedMagic;j.dispatch(5,waitJoinId);assert(!j.joinTarget);
        j.sheet.magic=0x44505353;j.dispatch(5,waitJoinId);assert(j.joinTarget);
        published=j.sheet;++revision;completed=GetTickCount();phase=Ready;
        assert(!j.canJoin());j.sync();
        assert(j.canJoin());j.previewTick();
        assert(j.canJoin());reply(MapAvailability::Installed);
        assert(j.canJoin() && j.joinTarget && !j.joinPressed);
        j.dispatch(5,waitJoinId);assert(!j.joinPressed);
        j.dispatch(5,rowId+1,true,100);j.dispatch(5,rowId+1,true,150);assert(!j.doubleJoin);
        j.dispatch(5,joinId);assert(j.joinPressed && j.connectCommand(cmd));
        assert(!strcmp(cmd,"connect 192.0.2.1:27016"));
        phase=Updating;j.dispatch(5,waitJoinId);assert(j.joinTarget);
        wcscpy_s(published.rows[1].raw,L"other_map");++revision;phase=Ready;j.sync();
        assert(j.canJoin());j.previewTick();assert(j.canJoin());
        assert(v.request!=v.response);
        reply(MapAvailability::Missing);assert(j.joinTarget && j.canJoin());
        j.dispatch(5,joinId);assert(j.joinPressed && j.connectCommand(cmd));
        phase=Updating;j.dispatch(5,waitJoinId);assert(j.joinTarget);
        wcscpy_s(published.rows[1].players,L"8 / 8");++revision;phase=Ready;j.sync();
        assert(j.joinTarget && j.canJoin() && !j.joinPressed);
        j.dispatch(5,joinId);assert(j.joinPressed && j.connectCommand(cmd));
        phase=Updating;j.dispatch(5,waitJoinId);
        published.rows[1].live=0;++revision;phase=Ready;j.sync();
        assert(!j.joinTarget && !j.canJoin());
        phase=Updating;j.dispatch(5,rowId);j.dispatch(5,waitJoinId);
        published.rows[0].port=27017;++revision;phase=Ready;j.sync();
        assert(j.selected<0 && !j.joinTarget && !j.canJoin());
        published.count=0;revision=0;
        puts("PASS: original join behavior, full-server highlighting at five sizes, missing and unknown maps, double clicks and refresh confirmation");
    }
    preview.select(L"");preview.mapped.store(nullptr);
}
int main(int argc,char** argv){
    using namespace ServerPlus;
    using namespace GroupLevel;
    if(argc==2 && !strcmp(argv[1],"--join")){joinTest();return 0;}
    static Sheet sample;
    sample.count=1;
    auto& r=sample.rows[0];r.ip=0xc0000201;r.port=27015;r.live=1;
    struct Keys:Symbols{
        void reg(int)override{} void* alloc(int)override{return nullptr;} void release(void*)override{}
        int symbol(const char* name,bool create)override{
            assert(!create);const char* names[]={"Game","difficulty","mode","Server","adronline","adrlocal","connectstring","name",
                "campaign","MissionInfo","DisplayTitle","chapter","Website","workshopid","Version","Author","builtin"};
            for(int i=0;i<_countof(names);i++)if(!strcmp(names[i],name))return i;
            return -1;
        }
    } keys;
    struct Entry:GroupLevel::Server{
        KV root{},n[17]{};
        unsigned long long id()override{return 0;}
        KV* details()override{return &root;}
        Entry(){
            for(int i=0;i<_countof(n);i++){n[i].symbol=i;n[i].type=1;}
            root.child=n;n[0].next=n+3;n[0].child=n+1;n[1].next=n+2;n[3].child=n+4;n[4].next=n+5;n[5].next=n+6;n[6].next=n+7;
            n[1].text="Normal";n[2].text="coop";n[4].text="192.0.2.1:27015";
        }
    };
    struct List:Manager{
        Entry e[2];
        void enable(bool)override{assert(false);}
        int count()override{return 65;}
        GroupLevel::Server* at(int i)override{return i>=63?&e[i-63]:nullptr;}
    } list;
    auto get=[&](){auto x=lookup(&list,&keys,r);return x.valid()?x.difficulty:0;};
    auto a=list.e[0].n,b=list.e[1].n;
    if(argc==2 && !strcmp(argv[1],"--map-update")){
        static PreviewMemory memory{};
        static Panel maps;
        maps.active=true;maps.sheet.count=2;
        preview.mapped.store(&memory);bridge.running=true;
        wcscpy_s(maps.sheet.rows[0].raw,L"atc2m1_road");
        wcscpy_s(maps.sheet.rows[1].raw,L"atc2m2_orchard");
        assert(maps.dispatch(5,updateMapsId) && memory.catalog.request==1 && command.load()==0);
        assert(maps.dispatch(5,updateMapsId) && memory.catalog.request==1);
        auto& fields=memory.catalog;
        fields.ack=1;fields.status=1;fields.revision=1;fields.count=1;
        wcscpy_s(fields.rows[0].raw,L"atc2m1_road");
        wcscpy_s(fields.rows[0].label,L"漫长死路 [1/5]");
        maps.updateLabels(false);assert(!*maps.sheet.rows[0].map);
        fields.revision=2;fields.status=2;
        assert(maps.updateLabels(false) && maps.mapState==2 && !wcscmp(maps.sheet.rows[0].map,fields.rows[0].label));
        assert(!*maps.sheet.rows[1].map && !maps.updateLabels(false));
        assert(maps.dispatch(5,updateMapsId) && fields.request==2);
        fields.ack=2;fields.status=3;
        assert(maps.updateLabels(false) && maps.mapState==3 && *maps.sheet.rows[0].map);
        puts("PASS: map update request, no duplicate, atomic label change and failed retry");
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--group-maps")){
        static Panel panel;
        static PreviewMemory memory;
        panel.active=true;panel.sheet.count=2;
        auto& first=panel.sheet.rows[0];
        auto& second=panel.sheet.rows[1];
        first=second=r;second.port++;first.mode=1;
        wcscpy_s(first.raw,L"bs2_3");wcscpy_s(first.map,first.raw);
        wcscpy_s(second.raw,L"City of Sky [1/4]");wcscpy_s(second.map,second.raw);
        for(auto nodes:{a,b}){
            nodes[2].next=nodes+8;nodes[8].next=nodes+9;nodes[9].child=nodes+10;nodes[9].next=nodes+11;
            nodes[8].text="mission_id";nodes[11].type=2;nodes[11].number=3;
        }
        a[10].text=u8"拜山2";b[10].text="City of Sky";
        a[10].next=a+12;a[12].next=a+14;a[14].next=a+16;
        a[12].text="http://steamcommunity.com/workshop/filedetails/?id=3864388307";
        a[14].text="1";a[16].text="0";
        b[4].text="192.0.2.1:27016";b[5].text=a[4].text;
        auto update=[&](){return fillMaps(panel.sheet,&list,&keys,panel.groupMaps);};
        assert(update() && !update());
        auto& hint=panel.groupMaps[0];
        wchar_t label[160]{};
        assert(!wcscmp(mapLabel(first,hint,label),L"拜山2 [第3章]"));
        assert(!wcscmp(first.raw,L"bs2_3") && !*panel.groupMaps[1].title);
        panel.setQuery(L"拜山");assert(panel.count==1);
        panel.dispatch(5,rowId);preview.mapped.store(&memory);
        assert(panel.previewTick() && memory.request && memory.group.chapter==3);
        assert(!wcscmp(memory.links.page.url,L"https://steamcommunity.com/sharedfiles/filedetails/?id=3864388307"));
        assert(!wcscmp(memory.links.page.version,L"1"));
        panel.publishCandidates();
        assert(memory.batch.count==1 && !(memory.batch.revision%2) &&
               !wcscmp(memory.batch.rows[0].hint.page.url,memory.links.page.url));
        assert(!wcscmp(memory.raw,first.raw) && !wcscmp(memory.group.title,L"拜山2"));
        wcscpy_s(memory.info.title,L"拜山2");memory.response=memory.request;
        panel.previewTick();assert(panel.hasDetails());
        auto oldRequest=memory.request;
        a[12].text="http://gamemaps.com/details/2700/";
        assert(update() && !panel.hasDetails() && panel.previewTick());
        assert(memory.request!=oldRequest && !wcscmp(memory.links.page.url,L"https://www.gamemaps.com/details/2700"));
        a[12].text="https://gamemaps.com.evil.invalid/details/2700";
        assert(update() && !*hint.page.url);
        a[12].text="https://www.gamemaps.com/details/2700";a[16].text="1";
        assert(update() && !*hint.page.url && !*hint.page.version);
        a[16].text="0";assert(update() && *hint.page.url);
        panel.previewTick();
        b[4].text=a[4].text;
        assert(update() && !*hint.title && !panel.hasDetails());
        assert(panel.previewTick() && memory.request!=memory.response);
        b[4].text="192.0.2.1:27016";b[11].number=1;
        assert(update() && panel.groupMaps[1].chapter==1);
        wcscpy_s(first.raw,L"津门末渡 · 停运之后 [�");wcscpy_s(first.map,L"津门末渡 - 停运之后 [�");
        assert(update() && !*hint.title);
        a[10].text=u8"津门末渡 · 停运之后";
        assert(update() && !wcscmp(mapLabel(first,hint,label),L"津门末渡 - 停运之后 [第3章]"));
        first.raw[0]=0;wcscpy_s(first.map,L"未知地图");
        assert(panel.previewTick() && memory.request && !*memory.raw);
        a[10].text="#L4D360UI_CampaignName_C1";
        assert(update() && !usable(hint.title) && *hint.campaign && *hint.page.url);
        a[12].text="https://steamcommunity.com/sharedfiles/filedetails/?l=english&id=573&source=foo#section";
        a[14].next=nullptr;
        assert(update() && !wcscmp(hint.page.url,L"https://steamcommunity.com/sharedfiles/filedetails/?id=573"));
        a[12].text="https://steamcommunity.com/sharedfiles/filedetails/?id=573&id=77";
        assert(update() && !*hint.page.url);
        a[12].text="www.gamemaps.com/details/2700/?locale=zh";
        auto secondHint=panel.groupMaps[1];
        b[11].number=2;
        assert(fillMaps(panel.sheet,&list,&keys,panel.groupMaps,0) &&
               !wcscmp(hint.page.url,L"https://www.gamemaps.com/details/2700"));
        assert(!memcmp(&secondHint,&panel.groupMaps[1],sizeof(secondHint)));
        a[10].text=u8"异名：隐藏地点（Grand Valley）";
        wcscpy_s(first.raw,L"异名：隐藏地点 [未名\ufffd");
        assert(update() && hint.chapter==3 && *hint.campaign);
        wcscpy_s(first.raw,L"异名：隐藏地点 [1/6\ufffd");
        assert(update() && !*hint.campaign);
        first.raw[0]=0;
        a[12].text="http://www.l4dmaps.com/details.php?file=2531";
        assert(update() && !wcscmp(hint.page.url,L"https://www.gamemaps.com/details/2531"));
        a[12].text="http://l4dmaps.com.evil.invalid/details.php?file=2531";
        assert(update() && !*hint.page.url);
        a[4].text="192.0.2.1:27099";a[16].text="0";a[14].next=a+16;
        a[12].text="https://www.gamemaps.com/details/2531";
        assert(fillMaps(panel.sheet,&list,&keys,panel.groupMaps,-1,true));
        assert(panel.sheet.count==3 && !panel.sheet.rows[2].live && panel.groupMaps[2].chapter==3);
        assert(!fillMaps(panel.sheet,&list,&keys,panel.groupMaps,-1,true) && panel.sheet.count==3);
        panel.setQuery(L"异名");
        assert(panel.count==1 && panel.dispatch(5,rowId) && panel.selected==2 && !panel.canJoin());
        panel.modeFilter=1;
        panel.rebuild();
        assert(panel.count==1 && panel.selected==2);
        panel.modeFilter=0;
        assert(panel.previewTick() && memory.request && memory.group.chapter==3);
        assert(!wcscmp(memory.links.page.url,L"https://www.gamemaps.com/details/2531"));
        panel.dispatch(5,offlineId);
        assert(panel.count==0 && panel.selected<0);
        puts("PASS: cached group server is searchable and cannot join without a live response");
        panel.sheet.magic=cachedMagic;
        assert(!supplementMaps(panel.sheet,panel.groupMaps));
        GroupHint live{};
        wcscpy_s(live.page.url,L"https://steamcommunity.com/sharedfiles/filedetails/?id=3864388307");
        preview.select(L"jugu_m1_1",true,live);
        wcscpy_s(memory.info.url,live.page.url);
        memory.batch.split=1;
        memory.response=memory.request;
        preview.select(L"jugu_m1_1",false,live);
        char url[256]{};
        assert(preview.url(url) && strstr(url,"=3864388307"));
        preview.select(L"jugu_m1_1",true,live);
        assert(!preview.url(url) && !memory.batch.split);
        puts("PASS: group link normalization, builtin rejection, candidate batch and first URL reset");
        preview.mapped.store(nullptr);
        puts("PASS: live map hints, search, preview invalidation, conflicts, truncation and empty maps");
        return 0;
    }
#ifdef SERVER_PLUS_MAP_COMPARE
    if(argc==2 && !strcmp(argv[1],"--map-compare")){
        static MapCompare::Report report;
        report.version=7;report.pass=3;
        wcscpy_s(report.stamp,L"12-26 00:03:24");
        sample.count=4;
        for(unsigned i=0;i<sample.count;i++){
            auto& row=sample.rows[i];
            row.ip=r.ip;row.port=27015+i;row.live=i!=2;
            wcscpy_s(row.name,L"private hostname");
        }
        r.mode=1;
        wcscpy_s(r.raw,L"津门末渡 · 停运之后 [�");
        wcscpy_s(r.map,L"津门末渡 - 停运之后 [�");
        wcscpy_s(sample.rows[1].raw,L"City of Sky [1/4]");
        wcscpy_s(sample.rows[3].raw,L"192.0.2.1:27018");
        for(auto nodes:{a,b}){
            nodes[2].next=nodes+8;nodes[8].next=nodes+9;nodes[9].child=nodes+10;nodes[9].next=nodes+11;
            nodes[8].text="campaign_id";nodes[11].type=2;nodes[11].number=2;
        }
        a[10].text=u8"津门末渡 · 停运之后";
        b[10].type=5;b[10].wide=L"City of Sky";
        b[4].text="192.0.2.1:27016";b[5].text=a[4].text;b[2].text="versus";
        assert(MapCompare::scan(sample,&list,&keys,report));
        assert(r.mode==1 && sample.rows[1].mode==2);
        assert(!strcmp(MapCompare::compare(report.rows[0]),"truncated_prefix"));
        assert(!strcmp(MapCompare::compare(report.rows[1]),"chapter_mismatch"));
        assert(!report.rows[2].live && !report.rows[3].priority);
        assert(report.seen==2 && !report.extraCount);
        b[4].text="192.0.2.1:27017";b[5].text=nullptr;
        MapCompare::scan(sample,&list,&keys,report);
        assert(report.extraCount==1 && report.extra[0].row==2 && report.extra[0].identity.chapter==2);
        b[4].text="192.0.2.1:27099";
        MapCompare::scan(sample,&list,&keys,report);
        assert(report.extraCount==1 && report.extra[0].row==-1);
        assert(MapCompare::write(report,L"native-only.tsv"));
        b[4].text="192.0.2.1:27016";b[5].text=a[4].text;
        b[11].type=1;b[11].text="1";
        assert(!MapCompare::scan(sample,&list,&keys,report));
        assert(!strcmp(MapCompare::compare(report.rows[1]),"same_title"));
        using MapCompare::Website;
        assert(report.rows[0].probe.website==Website::Missing);
        for(auto nodes:{a,b}){
            for(int i=12;i<16;i++)nodes[i].next=nodes+i+1;
            nodes[10].next=nodes+12;
            nodes[14].text="private version";
            nodes[15].text="private author";
            nodes[16].text="0";
        }
        a[12].text="https://steamcommunity.com/workshop/filedetails/?id=3860439516";
        unsigned long long id=3860439516;
        a[13].type=7;a[13].text=reinterpret_cast<const char*>(&id);
        b[12].type=5;b[12].wide=L"http://gamemaps.com/details/6691/";
        b[13].type=2;b[13].number=0;
        MapCompare::scan(sample,&list,&keys,report);
        const auto& probe=report.rows[0].probe;
        assert(probe.mission && probe.website==Website::Workshop && probe.pageId==id && probe.workshopId==id);
        assert(probe.version && probe.author && probe.hasBuiltin && probe.builtin==0);
        assert(report.rows[1].probe.website==Website::GameMaps && report.rows[1].probe.pageId==6691);
        b[12].wide=L"https://steamcommunity.com.evil.invalid/sharedfiles/filedetails/?id=1";
        MapCompare::scan(sample,&list,&keys,report,1);
        assert(!report.rows[0].live && report.rows[1].probe.website==Website::Other);
        assert(!report.rows[1].probe.pageId && !report.rows[3].live);
        assert(!strcmp(report.rows[1].probe.host,"external"));
        b[12].wide=L"https://www.example.invalid/private/token/455?auth=private";
        MapCompare::scan(sample,&list,&keys,report,1);
        assert(!strcmp(report.rows[1].probe.shape,"/:text/:text/:id?params"));
        assert(MapCompare::write(report,L"selected.tsv"));
        FILE* masked=nullptr;
        assert(!_wfopen_s(&masked,L"selected.tsv",L"rb"));
        char safe[2048]{};
        assert(fread(safe,1,sizeof(safe)-1,masked)>0);
        fclose(masked);
        assert(!strstr(safe,"private") && !strstr(safe,"example.invalid") && !strstr(safe,"auth="));
        b[12].wide=L"https://www.gamemaps.com/details/6691";
        static GroupHint selectedHints[1024];
        assert(MapCompare::scan(sample,&list,&keys,report,1,selectedHints));
        assert(report.rows[1].linked && !*selectedHints[0].title && !wcscmp(selectedHints[1].page.url,b[12].wide));
        assert(!MapCompare::scan(sample,&list,&keys,report,1,selectedHints));
        static MapCompare::Report saved;
        MapCompare::copyReport(saved,report);
        assert(saved.count==4 && saved.rows[1].linked && saved.selected==1);
        b[12].wide=L"";
        assert(MapCompare::scan(sample,&list,&keys,report,1,selectedHints) && !*selectedHints[1].page.url);
        assert(report.rows[1].probe.website==Website::Empty);
        assert(saved.rows[1].probe.pageId==6691);
        b[12].wide=L"https://steamcommunity.com/sharedfiles/filedetails/?id=123&secret=1";
        MapCompare::scan(sample,&list,&keys,report,1);
        assert(report.rows[1].probe.website==Website::Workshop && report.rows[1].probe.pageId==123);
        b[12].wide=L"http://store.steampowered.com";
        b[16].type=2;b[16].number=1;
        b[4].text=a[4].text;
        b[8].text=a[8].text;b[10].wide=L"津门末渡 · 停运之后";b[11].text="2";
        static GroupHint hints[1024];
        assert(MapCompare::scan(sample,&list,&keys,report,-1,hints));
        assert(report.rows[0].probeConflict && !report.rows[0].conflict && hints[0].chapter==2);
        assert(MapCompare::write(report,L"conflict.tsv"));
        b[10].wide=L"City of Sky";b[11].text="1";
        assert(!MapCompare::number(L"18446744073709551616"));
        assert(!MapCompare::number(L"-1"));
        assert(MapCompare::number(L"18446744073709551615")==~0ULL);
        b[4].text=a[4].text;
        MapCompare::scan(sample,&list,&keys,report);
        assert(!strcmp(MapCompare::compare(report.rows[0]),"ambiguous"));
        b[4].text="192.0.2.1:27016";
        MapCompare::scan(sample,&list,&keys,report);
        assert(MapCompare::write(report,L"sample-map-compare.tsv"));
        FILE* file=nullptr;
        assert(!_wfopen_s(&file,L"sample-map-compare.tsv",L"rb"));
        char output[4096]{};
        assert(fread(output,1,sizeof(output)-1,file)>0);
        fclose(file);
        assert(!strstr(output,"private") && !strstr(output,"192.0.2.") && !strstr(output,"http"));
        assert(strstr(output,"native_entries\tnative_only\tf4_inactive") && strstr(output,"detail_link\tsame_page\tinstallation"));
        assert(strstr(output,"City of Sky [1/4]"));
        assert(strstr(output,"\tworkshop\t3860439516\t3860439516\t1\t1\t0"));
        assert(strstr(output,"\tother\t\tzero_or_invalid\t1\t1\t1"));
        static Panel panel;
        panel.active=true;panel.sheet=sample;
        phase=Ready;panel.version=revision=7;
        panel.rebuild();
        panel.dispatch(5,rowId);
        assert(!panel.selectionDue(panel.selectionStart+499));
        panel.dispatch(5,rowId+1);
        assert(panel.selected==1 && panel.selectionDue(panel.selectionStart+500));
        assert(!panel.selectionDue(panel.selectionStart+1000));
        assert(panel.selectionDue(panel.selectionStart+2500) && !panel.selectionTarget);
        assert(!panel.selectionDue(panel.selectionStart+3000));
        panel.dispatch(5,rowId);
        panel.version=++revision;
        assert(!panel.selectionDue(panel.selectionStart+500) && !panel.selectionTarget);
        panel.dispatch(5,rowId);
        panel.clearSelection();
        assert(!panel.selectionDue(panel.selectionStart+500));
        puts("PASS: two bounded reads after selection, switch, refresh and deselection");
        puts("PASS: mission fields, public IDs, unsupported URLs, selected row and privacy");
        puts("PASS: map fields, online priority, ports, known modes, stale rows, chapter mismatch and duplicate endpoints");
        return 0;
    }
#endif
    b[4].text="192.0.2.1:27016";b[1].text="Impossible";
    assert(get()==2);r.port=27016;assert(get()==4);
    r.port=27017;assert(!get());
    wcscpy_s(r.name,L"同名");a[7].text=u8"同名";
    auto missing=lookup(&list,&keys,r);
    assert(!missing.valid());
    r.port=27015;
    b[4].text=a[4].text;assert(!get());
    b[5].text=b[4].text;b[4].text=nullptr;assert(get()==2);
    a[4].text=nullptr;assert(get()==4);
    a[6].text="192.0.2.1:27015";assert(get()==2);
    a[6].text="192.0.2.1:270150";assert(get()==4);a[6].text=nullptr;
    r.mode=2;assert(!get());r.mode=3;assert(!get());
    b[2].text="realism";assert(get()==4);b[2].text=nullptr;assert(get()==4);
    b[1].text="unknown";assert(!get());b[1].text="Easy";assert(get()==1);
    r.mode=0;b[2].text="versus";b[1].text="Normal";
    auto vs=lookup(&list,&keys,r);assert(vs.valid() && vs.mode==2 && vs.difficulty==0);
    b[2].text="coop";b[1].text=nullptr;
    auto co=lookup(&list,&keys,r);assert(co.valid() && co.mode==1 && !co.difficulty);
    b[2].text="other";assert(!lookup(&list,&keys,r).valid());
    r.mode=1;r.live=0;assert(!get());
    puts("PASS: full manager lookup, port changes, conflicts, online priority, mode and live checks");    KV game{},diff{};game.child=&diff;diff.symbol=17;diff.type=1;diff.text="Impossible";
    assert(level(value(find(&game,17)))==4 && !find(&game,18));
    assert(level("easy")==1 && level("Normal")==2 && level("Hard")==3 && !level("Hardcore") && !level(nullptr));
    diff.type=2;assert(!value(&diff));
    puts("PASS: simulated KeyValues, levels and endpoint checks");
    static Sheet bulk;bulk.count=5;
    for(int i=0;i<5;i++){bulk.rows[i].ip=0xc0000201;bulk.rows[i].port=27015+i;bulk.rows[i].live=1;}
    a[4].text="192.0.2.1:27015";a[5].text="192.0.2.1:27016";a[6].text=nullptr;a[2].text="versus";
    b[4].text="192.0.2.1:27016";b[5].text="192.0.2.1:27017";b[6].text="192.0.2.1:27018";b[2].text="realism";
    bulk.rows[2].mode=1;bulk.rows[3].live=0;
    assert(fillModes(bulk,&list,&keys));
    assert(bulk.rows[0].mode==2 && bulk.rows[1].mode==3 && bulk.rows[2].mode==1);
    assert(!bulk.rows[3].mode && !bulk.rows[4].mode);
    bulk.rows[0].mode=0;b[4].text=a[4].text;
    assert(!fillModes(bulk,&list,&keys) && !bulk.rows[0].mode);
    b[4].text=nullptr;b[6].text="192.0.2.1:27019";
    assert(fillModes(bulk,&list,&keys) && bulk.rows[4].mode==3);
    puts("PASS: batch mode lookup, port, priority, conflict and offline safeguards");
    if(argc==2 && !strcmp(argv[1],"--group"))return 0;
    static Panel filters;filters.active=true;filters.gotStars=true;filters.sheet.count=9;
    for(int i=0;i<9;i++){
        Row& item=filters.sheet.rows[i];item.ip=0xc0000201;item.port=27015+i;
        item.mode=i%8;item.live=i!=8;wcscpy_s(item.players,L"2 / 4");
    }
    filters.rebuild();
    auto choose=[](int n){
        assert(filters.dispatch(5,modeId) && filters.choosingMode);
        assert(filters.dispatch(5,modeChoiceId+n) && !filters.choosingMode && filters.modeFilter==n);
    };
    for(int m=1;m<=8;m++){choose(m);assert(filters.count==1 && filters.view[0]==m%8);}
    choose(0);assert(filters.count==9);
    filters.setQuery(L"对抗");assert(filters.count==2);
    choose(2);assert(filters.count==1 && filters.view[0]==2);
    filters.dispatch(5,emptyId);filters.dispatch(5,fullId);filters.dispatch(5,offlineId);
    assert(filters.count==1 && filters.modeFilter==2);
    filters.dispatch(5,onlyId);assert(filters.count==0);
    filters.dispatch(5,clearId);assert(filters.count==9 && !filters.modeFilter && !*filters.query);
    filters.sheet.magic=cachedMagic;choose(8);assert(!filters.count);
    choose(0);assert(filters.count==9);
    puts("PASS: nine picker options, exact mode vs search, combined filters and cached rows");
    joinTest();
    static PreviewMemory v{};
    static Panel p;
    preview.mapped.store(&v);phase=Ready;p.active=true;p.sheet.count=2;
    r.live=1;p.sheet.rows[0]=p.sheet.rows[1]=r;p.sheet.rows[1].port++;
    p.selected=0;p.selectedIp=r.ip;p.selectedPort=r.port;
    assert(p.ruleTick());v.ruleReply=p.ticket;v.difficulty=4;
    p.selected=1;p.selectedPort++;
    assert(p.ruleTick() && p.ruleDifficulty==0);p.ruleStart-=250;
    assert(!p.ruleTick() && !p.ruleDifficulty);
    v.ruleReply=p.ticket;v.difficulty=2;assert(p.ruleTick() && p.ruleDifficulty==2);
    phase=Updating;assert(!p.ruleTick() && p.ruleDifficulty==2 && !p.canJoin());
    p.formatRules(p.activity,p.sheet.rows[1]);assert(wcsstr(p.activity,L"中等"));
    p.formatRules(p.rules,p.sheet.rows[0]);assert(wcsstr(p.rules,L"正在刷新") && !wcsstr(p.rules,L"中等"));
    p.ruleMode=2;p.formatRules(p.rules,p.sheet.rows[1]);assert(!wcscmp(p.rules,L"对抗"));
    p.selected=0;p.selectedPort=r.port;assert(p.ruleTick() && !p.ruleDifficulty && !p.ruleMode);
    phase=Ready;p.version++;assert(p.ruleTick() && !p.ruleDifficulty);
    v.ruleReply=p.ticket;v.difficulty=0;p.ruleStart=GetTickCount()-300;
    assert(p.ruleTick() && !p.waiting && p.attempts==1);
    assert(!p.ruleTick() && p.attempts==1);
    for(unsigned i=2;i<=4;i++){
        p.ruleStart=GetTickCount()-(i==2?1300:i==3?4300:9300);
        assert(!p.ruleTick() && p.attempts==i);
    }
    assert(!p.ruleTick() && p.attempts==4);
    p.selected=1;p.selectedPort++;assert(p.ruleTick() && p.attempts==0);
    v.ruleReply=p.ticket;v.difficulty=0;p.ruleStart=GetTickCount()-300;
    assert(p.ruleTick() && !p.waiting && !p.ruleDifficulty);
    readyLevel=4;p.ruleStart=GetTickCount()-1400;
    assert(p.ruleTick() && p.ruleDifficulty==4 && p.attempts==2 && !v.ruleRequest);
    p.ruleStart=GetTickCount()-10000;assert(!p.ruleTick() && p.attempts==2);
    readyLevel=0;
    p.clearSelection();preview.mapped.store(nullptr);
    puts("PASS: delayed cache hit replaces unknown, then stops");
    puts("PASS: bounded retry after empty reply and exact connectstring");
    puts("PASS: selection and refresh reject stale replies");
    static Panel panel;
    assert(initServerPlusPaths());
    bool synthetic=argc==2 && !strcmp(argv[1],"--fixture");
    if(synthetic)writeSnapshotFixture();
    assert(readSnapshot());
    phase=Ready;completed=GetTickCount();panel.lastFull=GetTickCount();assert(panel.sync());
    printf("%s snapshot: %u servers, %d pages\n",synthetic?"Synthetic":"Real",panel.sheet.count,panel.pages());
    int modes[8]{};
    for(unsigned i=0;i<panel.sheet.count;++i)++modes[panel.sheet.rows[i].mode];
    printf("Tags: unknown=%d coop=%d versus=%d realism=%d other=%d\n",modes[0],modes[1],modes[2],modes[3],
        modes[4]+modes[5]+modes[6]+modes[7]);
    assert(panel.sheet.count>0 && panel.sheet.rows[0].name[0]);
    toolsTest();
    static Panel test;
    test.active=true;test.sheet.count=4;
    for(unsigned i=0;i<4;i++){
        auto& item=test.sheet.rows[i];item.ip=0xc0000201;item.port=27015+i;item.live=1;
    }
    test.rebuild();test.dispatch(5,rowId+1);
    auto& lost=test.sheet.rows[1];
    lost.live=0;
    for(int n=1;n<=3;n++){
        lost.misses=n;test.rebuild();
        assert(test.selected==1 && !test.canJoin() && test.view[n<3?1:3]==1);
    }
    test.dispatch(5,offlineId);assert(test.count==3 && test.selected<0 && test.hideOffline);
    test.dispatch(5,offlineId);assert(test.count==4 && test.view[3]==1);
    test.dispatch(5,offlineId);lost.live=1;lost.misses=0;test.rebuild();
    assert(test.count==4 && test.view[1]==1 && test.hideOffline);
    test.dispatch(5,clearId);assert(!test.hideOffline);
    puts("PASS: third miss at bottom, filter, recovery order and selection");
    wcscpy_s(test.sheet.rows[0].players,L"0 / 8");
    wcscpy_s(test.sheet.rows[1].players,L"8 / 8");
    wcscpy_s(test.sheet.rows[2].players,L"2 / 8");
    wcscpy_s(test.sheet.rows[3].players,L"—");
    test.sheet.rows[3].live=0;
    for(int mask=0;mask<8;mask++){
        test.dispatch(5,clearId);
        if(mask&1)test.dispatch(5,emptyId);
        if(mask&2)test.dispatch(5,fullId);
        if(mask&4)test.dispatch(5,offlineId);
        bool shown[4]{};
        for(int i=0;i<test.count;i++)shown[test.view[i]]=true;
        assert(shown[0]==!(mask&1) && shown[1]==!(mask&2) && shown[2] && shown[3]==!(mask&4));
    }
    test.dispatch(5,clearId);assert(test.count==4);
    test.dispatch(5,rowId);
    auto& row=test.sheet.rows[0];
    wcscpy_s(row.name,L"Selected");wcscpy_s(row.map,L"Repeated map");wcscpy_s(row.raw,L"c1m1_hotel");
    test.previewTick();
    wcscpy_s(preview.current,row.raw);auto& info=preview.info;
    wcscpy_s(info.title,L"死亡中心");wcscpy_s(info.source,L"游戏自带");wcscpy_s(info.installed,L"游戏自带");
    wcscpy_s(info.chapter,L"旅馆");
    wcscpy_s(preview.englishName,L"Dead Center - Hotel");
    int official=0,installed=0,link=0,whiteForest=0,authors=0,missingFields=0;
    int englishLines=0;
    auto render=[&](){
        auto button=[&](int,int,int,int id,const wchar_t*){if(id==addonId)link++;};
        auto text=[&](int x,int y,const wchar_t* s,int,COLORREF){
            if(x==736 && !wcscmp(s,L"旅馆"))assert(y==330);
            if(x==736 && !wcscmp(s,L"Dead Center - Hotel")){assert(y==354);++englishLines;}
            if(x==736 && !wcscmp(s,L"白森林 [2/4]"))whiteForest++;
            if(wcsstr(s,L"Valve"))authors++;
            if(wcsstr(s,L"未提供") || wcsstr(s,L"未找到对应附件") || wcsstr(s,L"安装状态未知") || wcsstr(s,L"暂无可核对的链接"))missingFields++;
            if(wcsstr(s,L"游戏自带"))official++;
            if(wcsstr(s,L"本地已找到地图"))installed++;
            assert(!wcsstr(s,L"无需下载附件"));
        };
        test.draw(0,0,[](int n){return n;},button,text,[](int,int,int,int){return true;});
    };
    wcscpy_s(info.author,L"Valve");
    render();assert(englishLines==1 && authors==1 && official==1 && !link && !wcsstr(test.detail,row.map) && wcsstr(test.detail,row.name));
    wcscpy_s(info.source,L"Steam 创意工坊");wcscpy_s(info.installed,L"本地已找到地图");
    wcscpy_s(info.url,L"https://steamcommunity.com/sharedfiles/filedetails/?id=6691");
    render();assert(installed==1 && link==1);
    wcscpy_s(row.raw,L"白森林 [2/4]");wcscpy_s(row.map,row.raw);
    test.previewTick();wcscpy_s(info.title,row.raw);
    wcscpy_s(info.author,L"未提供");wcscpy_s(info.source,L"未找到对应附件");
    wcscpy_s(info.installed,L"安装状态未知");
    render();assert(englishLines==2 && whiteForest==1 && link==1 && missingFields==4);
    preview.info={};preview.current[0]=preview.englishName[0]=0;
    puts("PASS: White Forest title once, missing metadata retained");
    puts("PASS: all eight filter combinations, reset, official map, addon link and footer");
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
            assert(buttons.count(offlineId) && buttons.count(updateMapsId));assert(buttons.count(backId) && buttons.count(prevId) && buttons.count(nextId) && buttons.count(reloadId));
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
puts("PASS: five resolutions and all rows");return 0;}
