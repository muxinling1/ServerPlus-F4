using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.IO.MemoryMappedFiles;
using System.Web.Script.Serialization;

internal static partial class Probe {
    static void AssertMap(bool ok,string note){
        if(!ok)throw new InvalidDataException(note);
    }
    static WorkshopItem TestItem(ulong id,string title,string body,params ulong[] children){
        return new WorkshopItem{Id=id,Title=title,Tags="Campaigns,Co-op",Body=body,Children=children,Created=100,Updated=200};
    }
    static void CheckRules(){
        var index=new Dictionary<ulong,WorkshopItem>();
        var directory=new List<CatalogEntry>();
        var raw=TestItem(1,"Example v2.0","[h2]Map names[/h2] [list] [*]aa_m1 [*]aa_m2 [/list]");
        var console=TestItem(77,"Console names","Map name in the console:\r\ncc_01\r\ncc_02\r\n");
        AssertMap(MapCatalog.BuildOnline(directory,new Dictionary<ulong,WorkshopItem>{{77,console}})
            .ContainsKey("cc_02"),"explicit console map names");
        index.Add(1,raw);
        var first=MapCatalog.BuildOnline(directory,index);
        AssertMap(first["aa_m1"].Url.EndsWith("=1") && first["aa_m2"].Title.EndsWith("[2/2]"),"codes and chapter order");
        index.Add(2,TestItem(2,"Example v1.0","map aa_m1\nmap aa_m2"));
        AssertMap(!MapCatalog.BuildOnline(directory,index).ContainsKey("aa_m1"),"version collision");
        index.Clear();
        var main=TestItem(3,"Episode [1/3]","map bb_m1",4,5);
        index.Add(3,main);
        index.Add(4,TestItem(4,"Episode [2/3]","Resource",3));
        AssertMap(MapCatalog.BuildOnline(directory,index)["bb_m1"].Url=="","missing part");
        index.Add(5,TestItem(5,"Optional music","Audio"));
        AssertMap(MapCatalog.BuildOnline(directory,index)["bb_m1"].Url=="","unrelated package");
        index[5].Title="Episode [3/3]";
        AssertMap(MapCatalog.BuildOnline(directory,index)["bb_m1"].Url.EndsWith("=3"),"dependency cycle");
        index.Add(6,TestItem(6,"Unofficial","map level_1"));
        index.Add(7,TestItem(7,"Music","map with no codes"));
        AssertMap(!MapCatalog.BuildOnline(directory,index).ContainsKey("level_1"),"generic code");
        var book=new CatalogEntry{Campaign="example",Title="Example v3.0",English="",Id=1,Codes=new[]{"aa_m1","aa_m2"},Url="https://steamcommunity.com/sharedfiles/filedetails/?id=1"};
        directory.Add(book);
        index.Add(1,raw);
        AssertMap(!MapCatalog.BuildOnline(directory,index).ContainsKey("aa_m1"),"explicit version disagreement");
        Console.WriteLine("PASS: code lists, versions, partial packages, conflicting links and dependency cycles");
    }
    static void CheckSchedule(string path){
        var now=DateTime.UtcNow;
        var item=TestItem(18,"Weekend","map ww_m1");
        item.Created=item.Updated=(uint)((now.Ticks-621355968000000000L)/10000000);
        bool fail=false;
        var seen=new List<string>();
        Func<int,int,ulong[],WorkshopQuery.Batch> read=(order,page,ids)=>{
            seen.Add(order+":"+page);
            if(fail)throw new IOException("offline");
            var batch=new WorkshopQuery.Batch{Total=220};
            if(page<=3)batch.Items.Add(item);
            else batch.Items.Add(TestItem(19,"Another","map ww_m2"));
            return batch;
        };
        Func<string,byte[]> offline=url=>{throw new IOException();};
        var cache=new MapUpdate(path,read,offline);
        AssertMap(cache.Due(now) && cache.Run(now,new string[0])==MapUpdate.Status.Partial,"first pages");
        AssertMap(!cache.Due(now.AddHours(23)) && cache.Due(now.AddHours(24)),"daily schedule");
        AssertMap(seen.Count==6 && cache.Index.ContainsKey("ww_m1"),"page budget");
        var reopened=new MapUpdate(path,read,offline);
        seen.Clear();reopened.Run(now.AddMinutes(1),new string[0]);
        AssertMap(seen.SequenceEqual(new[]{"1:4","19:4"}) && reopened.Index.ContainsKey("ww_m2"),"resume");
        fail=true;
        try{reopened.Run(now.AddDays(2),new string[0]);throw new Exception("unexpected query success");}catch(IOException){}
        var recovered=new MapUpdate(path,read,offline);
        AssertMap(recovered.Index.ContainsKey("ww_m2") && !recovered.Due(now.AddDays(2)),"failed update");
        File.WriteAllText(Path.Combine(path,"map-index-v1.json"),"{");
        AssertMap(new MapUpdate(path,read,offline).Index.ContainsKey("ww_m2"),"rollback");
        Console.WriteLine("PASS: daily schedule, manual refresh, resume, failed scan, backup");
    }
    static void CheckWebsiteRotation(string path){
        var entries=Enumerable.Range(1,10).Select(n=>new CatalogEntry {
            Campaign="zone"+n,Title="Example Zone "+n,English="",
            Codes=new[]{"zone"+n+"_start"},Url="https://www.gamemaps.com/details/"+(80000+n)
        }).ToList();
        // A previous cache has the existing directory cursor, but no priority cursor.
        var cached=new {Directory=entries,SiteCursor=3};
        File.WriteAllText(Path.Combine(path,"map-index-v1.json"),new JavaScriptSerializer().Serialize(cached));
        var seen=new List<CatalogEntry>();
        Func<string,byte[]> page=url=>{
            var entry=entries.SingleOrDefault(e=>e.Url==url);
            if(entry==null)throw new IOException("Directory offline");
            seen.Add(entry);
            string title=entry==entries[9]?"Unrelated page":entry.Title;
            return Encoding.UTF8.GetBytes("<title>"+title+"</title> "+entry.Codes[0]+new string(' ',1100));
        };
        var current=entries.Take(6).Select(e=>e.Codes[0]).ToArray();
        var now=DateTime.UtcNow;
        var all=new HashSet<CatalogEntry>();
        for(int round=0;round<2;++round){
            var updater=new MapUpdate(path,(order,p,ids)=>new WorkshopQuery.Batch(),page);
            seen.Clear();
            updater.Run(now.AddMinutes(round),current);
            AssertMap(seen.Count==5 && seen.Count(e=>current.Contains(e.Codes[0]))==3,"bounded current and directory review");
            all.UnionWith(seen);
            if(round==1){
                AssertMap(all.Count==entries.Count,"both review cursors resume after reopening");
                AssertMap(updater.Index[entries[5].Codes[0]].Url==entries[5].Url,"sixth current map gets its link");
                AssertMap(updater.Index[entries[9].Codes[0]].Url=="","unverified link stays hidden");
            }
        }
        Console.WriteLine("PASS: limited website budget with rotation through current maps and the directory");
    }
    // A small VPK v1 directory with inline data exercises the real mission and BSP readers.
    static void WriteMissionPack(string file,string mission,params string[] maps){
        using(var tree=new MemoryStream())
        using(var writer=new BinaryWriter(tree)){
            if(mission!=""){
                writer.Write(Encoding.UTF8.GetBytes("txt\0missions\0demo\0"));
                WriteInlineEntry(writer,Encoding.UTF8.GetBytes(mission));
                writer.Write((ushort)0);
            }
            if(maps.Length>0){
                writer.Write(Encoding.UTF8.GetBytes("bsp\0maps\0"));
                foreach(string map in maps){
                    writer.Write(Encoding.UTF8.GetBytes(map+"\0"));
                    WriteInlineEntry(writer,new byte[]{1});
                }
                writer.Write((ushort)0);
            }
            writer.Write((byte)0);
            using(var pack=new BinaryWriter(File.Create(file))){
                pack.Write(0x55aa1234u);pack.Write(1);pack.Write((int)tree.Length);pack.Write(tree.ToArray());
            }
        }
    }
    static void WriteInlineEntry(BinaryWriter writer,byte[] data){
        writer.Write(0);writer.Write((ushort)data.Length);writer.Write((ushort)32767);
        writer.Write(0);writer.Write(0);writer.Write((ushort)65535);writer.Write(data);
    }
    static void CheckLocalAvailability(string root){
        foreach(string dir in new[]{"left4dead2","left4dead2_dlc1","left4dead2_dlc2","left4dead2_dlc3","update"}){
            string folder=Directory.CreateDirectory(Path.Combine(root,dir)).FullName;
            WriteMissionPack(Path.Combine(folder,"pak01_dir.vpk"),"");
        }
        string addons=Directory.CreateDirectory(Path.Combine(root,"left4dead2","addons")).FullName;
        const string mission=@"""mission"" {
            ""Name"" ""TestTrip"" ""DisplayTitle"" ""Trip 2.0""
            ""modes"" { ""coop"" {
                ""1"" { ""Map"" ""trip_start"" ""DisplayName"" ""Departure"" }
                ""2"" { ""Map"" ""trip_end"" ""DisplayName"" ""Arrival"" }
            } }
        }";
        WriteMissionPack(Path.Combine(addons,"campaign.vpk"),mission,"trip_end");
        WriteMissionPack(Path.Combine(addons,"sky.vpk"),
            mission.Replace("TestTrip","CityOfSkyCC34").Replace("Trip 2.0","City of Sky")
                   .Replace("trip_start","sky_first").Replace("trip_end","sky_second"),"sky_second");
        var catalog=new MapCatalog(root);
        Action<string,string,int,MapAvailability,string> check=(raw,id,chapter,expected,code)=>{
            var map=catalog.LookupGroup(raw,id,"Trip 2.0",chapter);
            var actual=catalog.Availability(raw,map);
            AssertMap(actual==expected && (code==null || map.MapCode==code),
                "local group "+raw+" / "+id+" / "+chapter+" => "+map.MapCode+" "+actual+" expected "+code+" "+expected);
        };
        check("旅程 [2/2]","TestTrip",2,MapAvailability.Installed,"trip_end");
        check("","testtrip",2,MapAvailability.Installed,"trip_end");
        check("Trip 2.0 [\uFFFD","TestTrip",2,MapAvailability.Installed,"trip_end");
        check("旅程 [1/2]","TestTrip",1,MapAvailability.Missing,"trip_start");
        const string original="https://www.gamemaps.com/details/456";
        var nativePage=catalog.LookupGroup("旅程 [2/2]","TestTrip","Trip 2.0",2,original);
        AssertMap(nativePage.Url==original && nativePage.Source.Contains("组服提供") &&
            catalog.Availability("旅程 [2/2]",nativePage)==MapAvailability.Installed,"native page with installed chapter");
        var noTitle=catalog.LookupGroup("","TestTrip","",2,original);
        AssertMap(noTitle.Url==original && catalog.Availability("",noTitle)==MapAvailability.Installed,
            "native ID with local title");
        AssertMap(catalog.LookupGroup("旅程 [2/2]","TestTrip","Trip 2.0",1,original).Url=="","no stale link after chapter conflict");
        AssertMap(catalog.LookupGroup("旅程 [2/2]","TestTrip","Trip 2.0",2).Url=="","no page retained between servers");
        AssertMap(catalog.LookupGroup("unused_input","","Campaign Title",1,original).Title=="Campaign Title","native title alone");
        AssertMap(MapCatalog.InstallLabel(MapAvailability.Unknown,new MapInfo{ConflictingGroupChapter=true}).Contains("冲突"),
            "installation detail explains contradictory chapter data");
        check("旅程 [2/2]","WrongId",2,MapAvailability.Unknown,null);
        check("旅程 [2/2]","TestTrip",1,MapAvailability.Unknown,null);
        check("旅程 [2/3]","TestTrip",2,MapAvailability.Unknown,null);
        check("旅程 [2/1000]","TestTrip",2,MapAvailability.Unknown,null);
        check("旅程 [２/２]","TestTrip",2,MapAvailability.Unknown,null);
        check("旅程 1.0 [2/2]","TestTrip",2,MapAvailability.Unknown,null);
        check("trip_end","TestTrip",1,MapAvailability.Unknown,null);
        check("trip_end","TestTrip",2,MapAvailability.Installed,"trip_end");
        check("Trip 2.0 [1/\uFFFD","TestTrip",2,MapAvailability.Unknown,null);
        check("Different [\uFFFD","TestTrip",2,MapAvailability.Unknown,null);
        check("","TestTrip",0,MapAvailability.Unknown,null);
        check("","TestTrip",3,MapAvailability.Unknown,null);
        check("unknown_map","TestTrip",2,MapAvailability.Unknown,null);
        check("","",2,MapAvailability.Unknown,null);
        AssertMap(catalog.Availability("",catalog.LookupGroup("","TestTrip","[redacted]",2))==MapAvailability.Unknown,
            "placeholder title cannot confirm an empty map field");
        const string sky="天空之城 [2/2]";
        AssertMap(catalog.Availability(sky,catalog.Lookup(sky))==MapAvailability.Installed &&
            catalog.Lookup(sky).MapCode=="sky_second","verified bilingual alias uses the local chapter order");
        AssertMap(catalog.Availability("天空之城 [2/4]",catalog.Lookup("天空之城 [2/4]"))==MapAvailability.Unknown,
            "an alias cannot override a different chapter count");
        WriteMissionPack(Path.Combine(addons,"split.vpk"),mission.Replace("Departure","Other chapter art"),"trip_extra");
        catalog=new MapCatalog(root);
        check("旅程 [2/2]","TestTrip",2,MapAvailability.Installed,"trip_end");
        check("旅程 [1/2]","TestTrip",1,MapAvailability.Missing,"trip_start");
        WriteMissionPack(Path.Combine(addons,"mismatch.vpk"),mission.Replace(@"""Name""",@"""Version"" ""3"" ""Name"""));
        catalog=new MapCatalog(root);
        check("旅程 [2/2]","TestTrip",2,MapAvailability.Unknown,null);
        WriteMissionPack(Path.Combine(addons,"alternative.vpk"),
            mission.Replace("trip_start","alt_start").Replace("trip_end","alt_end"),"alt_end");
        catalog=new MapCatalog(root);
        check("旅程 [2/2]","TestTrip",2,MapAvailability.Unknown,null);
        File.WriteAllBytes(Path.Combine(addons,"unreadable.vpk"),new byte[]{0});
        catalog=new MapCatalog(root);
        check("trip_start","",0,MapAvailability.Unknown,"trip_start");
        check("trip_end","",0,MapAvailability.Installed,"trip_end");
        Console.WriteLine("PASS: local campaign ID, chapter order, missing BSP, incomplete scans and conflicting hints");
    }
    static void CheckGroupDownloads(){
        const string dniepr="https://www.gamemaps.com/details/2700";
        const string workshop="https://steamcommunity.com/sharedfiles/filedetails/?id=";
        const string title="巨谷：隐秘设施";
        const string codes="map jugu_m1_1\nmap jugu_m1_2\nmap jugu_m2_1\nmap jugu_m2_2\nmap jugu_m2_3\nmap jugu_finale coop";
        var ids=new ulong[]{3864388307,3864369748,3864395881};
        var items=new Dictionary<ulong,WorkshopItem>();
        for(int i=0;i<3;i++){
            var id=ids[i];
            items[id]=TestItem(id,title+" | Grand Valley: The Hidden Facility:  - Part "+(i+1)+"/3\n",
                codes,ids.Where(x=>x!=id).ToArray());
        }
        var catalog=new MapCatalog(Environment.CurrentDirectory);
        var directory=new List<CatalogEntry>();
        Action rebuild=()=>catalog.online=MapCatalog.BuildOnline(directory,items);
        Func<MapInfo> valley=()=>catalog.LookupGroup("jugu_m1_1","jugu6test",title,1,workshop+ids[0],"1");
        Func<string,int,string,string,MapInfo> river=(code,chapter,page,version)=>
            catalog.LookupGroup(code,"Dniepr","第聂伯河 Dniepr",chapter,page,version);
        rebuild();
        var bilingual=title+"（Grand Valley: The Hidden Facility）";
        var fever=catalog.LookupGroup("Fever Dream [1/2]","exemptfeverdream","Fever Dream",1);
        AssertMap(fever.MapCode=="exempt_feverdream_level1" && fever.Url==workshop+2824575970 &&
            fever.Source.Contains("地图库"),"reviewed page when group has no URL");
        var nativeOnly=catalog.LookupGroup("","Glubtastic3","Glubtastic 3",5);
        AssertMap(nativeOnly.MapCode=="Glubtastic3_4" && nativeOnly.Url.EndsWith("/24878") &&
            nativeOnly.LocalGroupChapter,"native-only campaign without A2S code");
        AssertMap(catalog.LookupGroup("","Other","Glubtastic 3",5).Url=="","native-only ID mismatch");
        var river2=catalog.LookupGroup("l4d2_ravenholmwar_2","ravenholmwar2","We Don't Go To Ravenholm 2",2);
        AssertMap(river2.Url.EndsWith("/2531") && river2.MapCode=="l4d2_ravenholmwar_2","reviewed alternate page");
        AssertMap(catalog.LookupGroup("永恒之音 [Ash to Ashes]","dune","Vox Aeterna",3).MapCode=="dune_03","named chapter");
        AssertMap(catalog.LookupGroup("永恒之音 [Ash to Ashes]","dune","Vox Aeterna",2).Url=="","wrong named chapter");
        AssertMap(catalog.LookupGroup("星际穿越 [2/6]","Left4SGC","Left4SGC BETA 2.2",2).Parts.Length==2,"two reviewed parts");
        AssertMap(catalog.LookupGroup("红色之城 [1/2]","RedCity","Red City",1,workshop+622802183).MapCode=="rc_streetsgameplay_final","two chapters");
        var localized=catalog.LookupGroup(title+" [未名\uFFFD","jugu6test",bilingual,2);
        AssertMap(localized.MapCode=="jugu_m1_2" && localized.Url==workshop+ids[0] &&
            localized.Parts.Length==3 && localized.LocalGroupChapter,"partial chapter label with bilingual mission");
        var clipped=catalog.LookupGroup(title+"（Grand V","jugu6test",bilingual,2);
        AssertMap(clipped.MapCode=="jugu_m1_2" && clipped.Url==workshop+ids[0],"truncated campaign in a different row");
        AssertMap(catalog.LookupGroup("巨谷:隐秘设施 [余烬之\uFFFD","jugu6test",bilingual,2).Url==workshop+ids[0],
            "localized punctuation and a cut chapter name");
        AssertMap(catalog.LookupGroup(title+" [1/6]","jugu6test",bilingual,2).Url=="","stale progress cannot select a release");
        AssertMap(valley().Parts.SequenceEqual(ids.Select(x=>workshop+x)) && valley().Url==workshop+ids[0],"three linked parts");
        catalog.remote["jugu_m1_1"]=new MapInfo{Title=title,Source="本地 VPK",MapCode="jugu_m1_1",Url=workshop+ids[0]};
        AssertMap(valley().Parts.Length==3,"known first page retains all three packages");
        catalog.remote.Remove("jugu_m1_1");
        AssertMap(catalog.Lookup("jugu_m1_1").Url=="" &&
            catalog.LookupGroup("jugu_m1_1","jugu6test",title,1).Url==workshop+ids[0],"reviewed offline campaign only");
        AssertMap(catalog.LookupGroup("jugu_m1_1","other",title,1,workshop+ids[0]).Url=="" &&
            catalog.LookupGroup("jugu_m1_1","jugu6test",title,1,workshop+ids[1]).Url=="","wrong campaign or part");
        AssertMap(river("waters_of_the_dniepr",2,dniepr,"2.0.1").Url==dniepr &&
            river("waters_of_the_dniepr",2,"","").Url==dniepr &&
            river("waters_of_the_dniepr",1,dniepr,"").Url=="" &&
            river("the_end",2,dniepr,"").Url=="" &&
            river("waters_of_the_dniepr",2,dniepr,"2.1").Url=="" &&
            river("waters_of_the_dniepr",2,dniepr+"?redirect","").Url=="","GameMaps release, code, chapter and version");
        var third=items[ids[2]];
        items.Remove(ids[2]);rebuild();
        AssertMap(valley().Url=="","missing third part");
        items.Add(third.Id,third);
        third.Body=codes.Replace("jugu_m2_1","other_m2");rebuild();
        AssertMap(valley().Url=="","different chapter order");
        third.Body=codes;third.Title=title+" v2.0 Part 3/3";rebuild();
        AssertMap(valley().Url=="","different version");
        third.Title=items[ids[0]].Title.Replace("1/3","3/3");
        third.Children=new[]{ids[0]};rebuild();
        AssertMap(valley().Url=="","unlinked package");
        third.Children=new[]{ids[0],ids[1]};rebuild();
        items.Add(99,TestItem(99,title+" v2.0",codes));rebuild();
        AssertMap(valley().Url=="","independent competing edition");
        items.Remove(99);rebuild();
        string name=@"Local\ServerPlus13.mapcheck."+Guid.NewGuid().ToString("N")+".";
        const int links=427800;
        const int batch=links+548;
        using(var mm=MemoryMappedFile.CreateNew(name+"preview",batch+176+1024*996))
        using(var view=mm.CreateViewAccessor()){
            var worker=new PreviewWorker(catalog,name);
            var loop=typeof(PreviewWorker).GetMethod("Loop",System.Reflection.BindingFlags.NonPublic|System.Reflection.BindingFlags.Instance);
            var thread=new Thread(()=>loop.Invoke(worker,null)){IsBackground=true};
            view.Write(1016,0x20080);
            view.Write(links,0x314b4e4c);
            view.Write(batch,0x324b4e4c);
            Action<int,string,int> put=(offset,value,length)=>{
                var bytes=Encoding.Unicode.GetBytes(value.PadRight(length,'\0'));
                view.WriteArray(offset,bytes,0,bytes.Length);
            };
            Action<int,string,string,string,int,string> request=(seq,raw,campaign,display,chapter,url)=>{
                view.Write(0,0);
                put(8,raw,48);put(132352,campaign,128);put(132608,display,128);
                view.Write(132864,chapter);put(links+4,url,80);
                view.Write(4,Environment.TickCount);view.Write(0,seq);
                for(int n=0;n<100 && view.ReadInt32(128)!=seq;n++)Thread.Sleep(15);
                AssertMap(view.ReadInt32(128)==seq,"preview response "+seq);
            };
            thread.Start();
            try{
                request(1,"jugu_m1_1","jugu6test",title,1,workshop+ids[0]);
                var buf=new byte[160];view.ReadArray(856,buf,0,buf.Length);
                AssertMap(Encoding.Unicode.GetString(buf).TrimEnd('\0')==workshop+ids[0] &&
                    view.ReadInt32(batch+172)==1 && view.ReadInt16(links+228)==0,"only first page in preview");
                request(2,"waters_of_the_dniepr","Dniepr","第聂伯河 Dniepr",2,dniepr);
                AssertMap(view.ReadInt32(batch+172)==0 &&
                    view.ReadInt16(856)=='h',"selection clears remaining packages");
                view.Write(links,0);
                request(3,"waters_of_the_dniepr","Dniepr","第聂伯河 Dniepr",2,dniepr);
                AssertMap(view.ReadInt16(856)==0,"older core ignores extra fields");
            }finally{Stopping=true;thread.Join(2000);Stopping=false;}
        }
        Console.WriteLine("PASS: group page, chapter and version, three packages, missing dependencies, IPC and legacy layout");
    }
    static void CheckGroupReview(string folder){
        const string workshop="https://steamcommunity.com/sharedfiles/filedetails/?id=";
        const string site="https://www.gamemaps.com/details/1234";
        const string codes="map new_m1\nmap new_m2";
        var items=new Dictionary<ulong,WorkshopItem>{
            {12,TestItem(12,"New Road v2.0",codes)},
            {13,TestItem(13,"New Road v2.0 Part 1/2",codes,14)},
            {14,TestItem(14,"New Road v2.0 Part 2/2",codes,13)},
            {15,TestItem(15,"New Road v2.0",codes,13,14)},
            {16,TestItem(16,"New Road v2.0",codes,17)}
        };
        items[15].Type=2;
        var queries=new List<ulong>();
        var state=new MapUpdate.State();
        state.Directory.Add(new CatalogEntry{Title="New Road",English="",Campaign="road",Url=site,
            Codes=new[]{"new_m1","new_m2"}});
        File.WriteAllText(Path.Combine(folder,"map-index-v1.json"),new JavaScriptSerializer().Serialize(state));
        var updater=new MapUpdate(folder,(order,page,ids)=>{
            var result=new WorkshopQuery.Batch();
            foreach(var id in ids){
                queries.Add(id);
                if(items.ContainsKey(id))result.Items.Add(items[id]);
                else result.Unavailable.Add(id);
            }
            return result;
        },url=>Encoding.UTF8.GetBytes("<title>New Road</title> new_m1 new_m2"));
        var catalog=new MapCatalog(Environment.CurrentDirectory);
        var urls=new[]{workshop+12,workshop+12,workshop+13,workshop+15,workshop+16,site,site,
            "https://steamcommunity.com.evil.invalid/sharedfiles/filedetails/?id=18"};
        catalog.groupPages=updater.ReviewGroups(urls,DateTime.UtcNow);
        AssertMap(queries.Count==6 && queries.Distinct().Count()==6 && catalog.groupPages.Count==5,"deduplicate pages and dependencies");
        updater.ReviewGroups(urls,DateTime.UtcNow);
        AssertMap(queries.Count==6,"repeat refresh keeps session evidence");
        var evidence=new CatalogEntry{Campaign="missionlong",Title="远方之外",English="Beyond the Exosphere",
            Codes=new[]{"new_m1","new_m2"},NeedsCodes=true,Id=999,Url=workshop+999};
        catalog.groupDirectory=MapCatalog.GroupDirectory(new[]{evidence});
        const string cut="远方之外 Beyond the Exosphe";
        const string full="远方之外 Beyond the Exosphere";
        var tentative=catalog.LookupGroup(cut,"missionlong",full,2);
        AssertMap(tentative.Url==workshop+999 && tentative.MapCode=="" &&
            catalog.Availability(cut,tentative)==MapAvailability.Unknown,"a candidate alone cannot prove installed");
        evidence.NeedsCodes=false;
        var recovered=catalog.LookupGroup(cut,"missionlong",full,2);
        AssertMap(recovered.MapCode=="new_m2" && recovered.Url==workshop+999,"restore code from truncated bilingual title");
        AssertMap(catalog.LookupGroup("new_m1","missionlong",full,2).Url=="" &&
            catalog.LookupGroup(cut,"different",full,2).Url=="" &&
            catalog.LookupGroup(cut,"missionlong",full,3).Url=="","chapter, campaign and bounds");
        var alternate=new CatalogEntry{Campaign="missionlong",Title=full,English="",Codes=evidence.Codes,
            Id=998,Url=workshop+998};
        catalog.groupDirectory=MapCatalog.GroupDirectory(new[]{evidence,alternate});
        AssertMap(catalog.LookupGroup(cut,"missionlong",full,2).Url=="","conflicting campaign pages");
        catalog.groupDirectory.Clear();
        Func<string,int,string,string,MapInfo> resolve=(raw,chapter,url,version)=>
            catalog.LookupGroup(raw,"road","New Road",chapter,url,version,"Map author");
        var single=resolve("new_m2",2,workshop+12,"2.0");
        var unverified=resolve("new_m2",2,workshop+999,"");
        AssertMap(unverified.Url==workshop+999 && unverified.Source.Contains("待确认") &&
            catalog.Availability("new_m2",unverified)==MapAvailability.Unknown,"uncorroborated page is not an install record");
        AssertMap(resolve("new_m2",2,workshop+999+"&redirect=foo","").Url=="","noncanonical page blocked");
        AssertMap(single.Url==workshop+12 && single.Source.Contains("2.0") && single.Author=="Map author","single and metadata");
        AssertMap(resolve("new_m1",2,workshop+12,"2.0").Url=="" &&
            resolve("new_m2",2,workshop+12,"1.0").Url=="" && resolve("other_m2",2,workshop+12,"2.0").Url=="","bad chapter or version");
        AssertMap(resolve("new_m1",1,workshop+13,"2.0").Parts.Length==2 &&
            resolve("new_m1",1,workshop+15,"2.0").Source.Contains("合集") &&
            resolve("new_m1",1,workshop+16,"2.0").Url=="","split, collection, missing child");
        AssertMap(resolve("new_m2",2,site,"").Url==site &&
            catalog.LookupGroup("new_m2","wrong","New Road",2,site).Url=="","website evidence and ID");
        AssertMap(catalog.Lookup("new_m2").Url=="" && updater.Index["new_m2"].Url=="","session only");
        const int batch=428348;
        using(var mm=MemoryMappedFile.CreateNew(null,batch+176+1024*996))
        using(var view=mm.CreateViewAccessor()){
            var worker=new PreviewWorker(catalog,"");
            const System.Reflection.BindingFlags f=System.Reflection.BindingFlags.NonPublic|System.Reflection.BindingFlags.Instance;
            var type=typeof(PreviewWorker);
            var tick=type.GetMethod("UpdateCatalog",f);
            type.GetField("updater",f).SetValue(worker,updater);
            worker.Visible=true;
            items[18]=TestItem(18,"New Road",codes);
            view.Write(batch,0x324b4e4c);
            view.Write(batch+4,1);
            view.Write(batch+8,2);
            var url=Encoding.Unicode.GetBytes(workshop+18+"\0");
            for(int i=0;i<2;i++)view.WriteArray(batch+176+i*996+516,url,0,url.Length);
            tick.Invoke(worker,new object[]{view});
            AssertMap(!queries.Contains(18),"partial batch ignored");
            view.Write(batch+4,2);
            for(int n=0;n<100 && !catalog.groupPages.ContainsKey(workshop+18);n++){
                tick.Invoke(worker,new object[]{view});
                Thread.Sleep(10);
            }
            AssertMap(queries.Count(x=>x==18)==1 && resolve("new_m1",1,workshop+18,"").Url==workshop+18,
                "batch verified before selection");
            view.Write(batch+4,4);
            tick.Invoke(worker,new object[]{view});
            AssertMap(queries.Count(x=>x==18)==1,"same list does not requery");
        }
        AssertMap(catalog.LookupGroup("巨谷：隐秘设施（Grand V","jugu6test","巨谷：隐秘设施",4).Url=="",
            "truncated label alone cannot supply missing packages");
        Console.WriteLine("PASS: group priority, deduplication, metadata, package validation, collections and site evidence");
    }
    static void CheckPreview(string folder){
        string name=@"Local\ServerPlus13.mapcheck."+Guid.NewGuid().ToString("N")+".";
        using(var mm=MemoryMappedFile.CreateNew(name+"preview",132868+20+1024*288))
        using(var view=mm.CreateViewAccessor()){
            var catalog=new MapCatalog(Environment.CurrentDirectory);
            var builtIn=catalog.Lookup("bioshockrapturelevel2final");
            catalog.online["bioshockrapturelevel2final"]=new MapInfo{Title="Unverified",Url=""};
            AssertMap(builtIn.Url.EndsWith("=3802601062") &&
                catalog.Lookup("bioshockrapturelevel2final").Url==builtIn.Url,"verified fallback survives an online title");
            var worker=new PreviewWorker(catalog,name);
            const int start=132868;
            view.Write(1016,0x20080);
            var updater=new MapUpdate(folder,(o,p,ids)=>{
                var batch=new WorkshopQuery.Batch{Total=1};
                batch.Items.Add(TestItem(42,"New Campaign","map extra_start1\nmap extra_end2"));
                return batch;
            },url=>{throw new IOException();});
            var type=typeof(PreviewWorker);
            const System.Reflection.BindingFlags f=System.Reflection.BindingFlags.NonPublic|System.Reflection.BindingFlags.Instance;
            type.GetField("updater",f).SetValue(worker,updater);
            var tick=type.GetMethod("UpdateCatalog",f);
            worker.SetRows(new[]{"extra_end2"});
            worker.Visible=true;
            for(int i=0;i<2;i++){
                if(i==1)view.Write(start,1);
                tick.Invoke(worker,new object[]{view});
                AssertMap(view.ReadInt32(start+8)==1 && view.ReadInt32(start+4)==i,"request");
                for(int n=0;n<100 && view.ReadInt32(start+8)==1;n++){
                    Thread.Sleep(20);tick.Invoke(worker,new object[]{view});
                }
                AssertMap(view.ReadInt32(start+8)==5 && view.ReadInt32(start+16)==1,"completed");
                var buf=new byte[192];view.ReadArray(start+20+96,buf,0,192);
                AssertMap(Encoding.Unicode.GetString(buf).TrimEnd('\0')=="New Campaign [2/2]" &&
                    catalog.Lookup("extra_end2").Url.EndsWith("=42"),"labels and details");
                int stamp=view.ReadInt32(start+12);
                tick.Invoke(worker,new object[]{view});
                AssertMap(stamp%2==0 && stamp==view.ReadInt32(start+12),"stable revision");
            }
            Console.WriteLine("PASS: daily and manual requests through preview IPC, refreshed labels and details");
        }
    }
    internal static int TestMain(string[] args){
        string root=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try{
            Environment.CurrentDirectory=args[0];
            CheckLocalAvailability(Path.Combine(root,"local"));
            CheckRules();CheckSchedule(root);
            CheckWebsiteRotation(Directory.CreateDirectory(Path.Combine(root,"sites")).FullName);
            CheckPreview(Directory.CreateDirectory(Path.Combine(root,"ipc")).FullName);
            CheckGroupDownloads();
            CheckGroupReview(Directory.CreateDirectory(Path.Combine(root,"groups")).FullName);
            return 0;
        }catch(Exception ex){Console.WriteLine(ex);return 1;}
    }
}
class MapStudyTest { public static int Main(string[] args){return Probe.TestMain(args);} }
