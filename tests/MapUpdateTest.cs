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
            CheckRules();CheckSchedule(root);
            CheckWebsiteRotation(Directory.CreateDirectory(Path.Combine(root,"sites")).FullName);
            CheckPreview(Directory.CreateDirectory(Path.Combine(root,"ipc")).FullName);
            return 0;
        }catch(Exception ex){Console.WriteLine(ex);return 1;}
    }
}
class MapStudyTest { public static int Main(string[] args){return Probe.TestMain(args);} }
