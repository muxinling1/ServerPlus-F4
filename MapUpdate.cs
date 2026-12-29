using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Web.Script.Serialization;

internal static partial class Probe {
    // Persist the source evidence, not a ready-to-execute command or a raw URL
    // from a workshop description. Rebuild the lookup table on every load.
    sealed class MapUpdate {
        internal sealed class State {
            public long LastAttempt,LastSuccess,Window;
            public int NewPage=1,UpdatedPage=1,ReviewCursor,SiteCursor,PrioritySiteCursor;
            public List<CatalogEntry> Directory=new List<CatalogEntry>();
            public Dictionary<string,WorkshopItem> Items=new Dictionary<string,WorkshopItem>();
            public List<ulong> Missing=new List<ulong>();
            public List<ulong> Pending=new List<ulong>();
            public bool SitePending;
        }
        internal enum Status { Idle,Updating,Updated,Failed,Partial,SitesOffline }
        const int MaxBytes=24*1024*1024;
        readonly string path;
        readonly JavaScriptSerializer json=new JavaScriptSerializer{MaxJsonLength=MaxBytes,RecursionLimit=16};
        readonly Func<int,int,ulong[],WorkshopQuery.Batch> query;
        readonly Func<string,byte[]> fetch;
        State state;
        internal Dictionary<string,MapInfo> Index {get;private set;}
        internal Dictionary<string,CatalogEntry> GroupDirectory {get;private set;}
        // Group pages are evidence for the current session only. Never write a
        // server's proposed page into the persistent map directory.
        readonly Dictionary<string,CatalogEntry> reviewed=new Dictionary<string,CatalogEntry>();
        DateTime reviewDay;
        internal Dictionary<string,CatalogEntry> ReviewGroups(string[] urls,DateTime now){
            if(reviewDay==default(DateTime) || now-reviewDay>=TimeSpan.FromDays(1) || now<reviewDay){
                reviewed.Clear();
                reviewDay=now;
            }
            var pages=urls.Where(x=>!String.IsNullOrEmpty(x) && MapCatalog.SafeUrl(x)==x)
                .Distinct().Where(x=>!reviewed.ContainsKey(x)).ToArray();
            if(pages.Length==0)return new Dictionary<string,CatalogEntry>(reviewed);
            var copy=new State{Directory=state.Directory,Items=new Dictionary<string,WorkshopItem>(state.Items)};
            var ids=pages.Where(x=>x.StartsWith("https://steamcommunity.com/",StringComparison.Ordinal))
                .Select(x=>{ulong id;return UInt64.TryParse(x.Substring(x.IndexOf('=')+1),out id)?id:0;})
                .Where(x=>x!=0).ToArray();
            var requested=new HashSet<ulong>();
            for(int depth=0;ids.Length>0 && depth<8;depth++){
                var batch=ids.Where(x=>requested.Add(x)).Take(1024).ToArray();
                for(int i=0;i<batch.Length;i+=50){
                    if(query==null)continue;
                    try{ReadDetails(copy,batch.Skip(i).Take(50).ToArray());}
                    catch(Exception){/* Retain cached evidence if Steam is offline. */}
                }
                ids=batch.Where(x=>copy.Items.ContainsKey(x.ToString()))
                    .SelectMany(x=>copy.Items[x.ToString()].Children).Distinct().ToArray();
            }
            var items=copy.Items.Values.ToDictionary(x=>x.Id);
            foreach(string url in pages){
                string html=null;
                if(fetch!=null && url.StartsWith("https://www.gamemaps.com/",StringComparison.Ordinal) &&
                   copy.Directory.Any(x=>x.Url==url && !x.PageVerified)){
                    try{html=Encoding.UTF8.GetString(fetch(url));}catch(Exception){}
                }
                reviewed[url]=MapCatalog.GroupRelease(url,copy.Directory,items,html);
            }
            return new Dictionary<string,CatalogEntry>(reviewed);
        }
        internal MapUpdate(string folder,Func<int,int,ulong[],WorkshopQuery.Batch> query,Func<string,byte[]> fetch){
            path=Path.Combine(folder,"map-index-v1.json");
            this.query=query;
            this.fetch=fetch;
            state=Load(path)??Load(path+".bak")??new State();
            Index=Build(state);
            GroupDirectory=MapCatalog.GroupDirectory(state.Directory);
        }
        static Dictionary<string,MapInfo> Build(State data){
            return MapCatalog.BuildOnline(data.Directory,data.Items.Values.ToDictionary(x=>x.Id));
        }
        State Load(string file){
            try{
                var info=new FileInfo(file);
                if(!info.Exists || info.Length>MaxBytes)return null;
                var data=json.Deserialize<State>(File.ReadAllText(file,Encoding.UTF8));
                if(data==null || data.Directory==null || data.Items==null || data.Missing==null || data.Pending==null ||
                   data.NewPage<0 || data.UpdatedPage<0 || data.ReviewCursor<0 || data.SiteCursor<0 || data.PrioritySiteCursor<0 ||
                   data.Items.Count>10000 || data.Directory.Count>5000 ||
                   data.Items.Any(p=>p.Value==null || p.Key!=p.Value.Id.ToString() || p.Value.Children==null ||
                       p.Value.Children.Length>1024 || p.Value.Title==null || p.Value.Body==null || p.Value.Tags==null) ||
                   data.Directory.Any(e=>e==null || e.Codes==null || e.Codes.Any(c=>String.IsNullOrEmpty(c)) ||
                       String.IsNullOrWhiteSpace(e.Title) || e.English==null || e.Campaign==null || e.Url==null))return null;
                return data;
            }catch(IOException){}catch(UnauthorizedAccessException){}catch(ArgumentException){}catch(InvalidOperationException){}
            return null;
        }
        void Save(State data){
            var bytes=Encoding.UTF8.GetBytes(json.Serialize(data));
            if(bytes.Length>MaxBytes)throw new InvalidDataException();
            string temporary=path+".tmp";
            using(var stream=new FileStream(temporary,FileMode.Create,FileAccess.Write,FileShare.None)){
                stream.Write(bytes,0,bytes.Length);stream.Flush(true);
            }
            if(File.Exists(path))File.Replace(temporary,path,Load(path)!=null?path+".bak":null);
            else File.Move(temporary,path);
        }
        internal bool Due(DateTime now){
            return state.LastAttempt<=0 || state.LastAttempt>now.Ticks ||
                now.Ticks-state.LastAttempt>=TimeSpan.TicksPerDay;
        }
        static long Unix(DateTime now){return (now.Ticks-621355968000000000L)/TimeSpan.TicksPerSecond;}
        static bool Same(WorkshopItem old,WorkshopItem next){
            return old.Updated==next.Updated && old.Title==next.Title && old.Body==next.Body &&
                old.Tags==next.Tags && old.Type==next.Type && old.Children.SequenceEqual(next.Children);
        }
        static void Merge(State data,WorkshopQuery.Batch batch){
            foreach(ulong id in batch.Unavailable){
                data.Items.Remove(id.ToString());
                if(!data.Missing.Contains(id))data.Missing.Add(id);
            }
            foreach(var item in batch.Items){
                WorkshopItem old;
                if(data.Items.TryGetValue(item.Id.ToString(),out old) && Same(old,item))continue;
                data.Missing.Remove(item.Id);
                data.Items[item.Id.ToString()]=item;
                foreach(ulong child in item.Children)
                    if(!data.Items.ContainsKey(child.ToString()) && !data.Pending.Contains(child))data.Pending.Add(child);
            }
        }
        int ReadPages(State data,int order,int page){
            if(page==0)return 0;
            // The first pass bootstraps recent entries. Later passes overlap
            // the last completed window and inspect the entire page.
            long cutoff=(data.LastSuccess==0?data.Window-7*86400:data.LastSuccess-2*86400);
            for(int n=0;n<3;n++,page++){
                var batch=query(order,page,null);
                if(batch.Items.Count==0 && batch.Total>=(page-1)*50+1 && batch.Unavailable.Count==0)
                    throw new InvalidDataException("Empty workshop page");
                Merge(data,batch);
                if(page*50>=batch.Total || (batch.Items.Count>0 &&
                    batch.Items.All(x=>(order==1?x.Created:x.Updated)<cutoff)))return 0;
            }
            return page;
        }
        void ReadDetails(State data,ulong[] ids){
            if(ids.Length==0)return;
            var batch=query(0,0,ids);
            var received=new HashSet<ulong>(batch.Items.Select(x=>x.Id));
            received.UnionWith(batch.Unavailable);
            if(ids.Any(id=>!received.Contains(id)))throw new InvalidDataException("Incomplete workshop response");
            Merge(data,batch);
        }
        bool ReadDirectory(State data){
            try{
                var chinese=Encoding.UTF8.GetString(fetch(MapCatalog.ChineseDirectory));
                string guide="",codes="";
                try{guide=Encoding.UTF8.GetString(fetch(MapCatalog.Guide));}catch(IOException){}
                try{codes=Encoding.UTF8.GetString(fetch(MapCatalog.CodeTable));}catch(IOException){}
                var directory=MapCatalog.ReadDirectories(chinese,guide,codes);
                if(directory.Count<data.Directory.Count*0.8 || guide.Length<10000 || codes.Length<5000)
                    return false;
                var previous=data.Directory.Where(x=>x.PageVerified).Select(x=>x.Url+"|"+String.Join("|",x.Codes)).ToList();
                foreach(var item in directory)item.PageVerified=previous.Contains(item.Url+"|"+String.Join("|",item.Codes));
                data.Directory=directory;
                return true;
            }catch(Exception){return false;}
        }
        static bool OnList(CatalogEntry book,string raw){
            if(String.IsNullOrEmpty(raw))return false;
            if(book.Codes.Contains(raw,StringComparer.OrdinalIgnoreCase))return true;
            int bracket=raw.IndexOf('[');
            if(bracket<1)return false;
            string label=raw.Substring(0,bracket).Trim().Replace("：","").Replace(":","");
            return label.Equals(book.Title.Replace("：","").Replace(":",""),StringComparison.OrdinalIgnoreCase) ||
                label.Equals(book.English,StringComparison.OrdinalIgnoreCase) ||
                (book.Campaign.Equals("atc2longdeadroad",StringComparison.OrdinalIgnoreCase) && label=="漫长死路");
        }
        static CatalogEntry[] NextSites(CatalogEntry[] sites,int limit,ref int cursor){
            if(sites.Length==0){cursor=0;return sites;}
            int start=cursor%sites.Length;
            var batch=sites.Skip(start).Concat(sites.Take(start)).Take(limit).ToArray();
            cursor=(start+batch.Length)%sites.Length;
            return batch;
        }
        void Review(State data,string[] currentMaps){
            // First verify the current server list, then the next batch from
            // the cross-checked directories. A missing dependency blocks links.
            var priority=data.Directory.Where(book=>currentMaps.Any(raw=>OnList(book,raw))).ToArray();
            var steam=data.Directory.Where(e=>e.Id!=0).OrderByDescending(e=>e.Priority).Select(e=>e.Id).Distinct().ToArray();
            if(data.ReviewCursor>=steam.Length)data.ReviewCursor=0;
            var ids=priority.Where(e=>e.Id!=0).Select(e=>e.Id)
                .Concat(data.Missing.Take(8))
                .Concat(steam.Skip(data.ReviewCursor).Take(40)).Distinct().ToArray();
            for(int i=0;i<ids.Length;i+=50)ReadDetails(data,ids.Skip(i).Take(50).ToArray());
            data.ReviewCursor+=40;
            for(int n=0;n<4 && data.Pending.Count>0;n++){
                var next=data.Pending.Distinct().Where(id=>!data.Items.ContainsKey(id.ToString()) && !data.Missing.Contains(id)).Take(50).ToArray();
                ReadDetails(data,next);
                data.Pending.RemoveAll(id=>data.Items.ContainsKey(id.ToString()) || data.Missing.Contains(id));
            }
            var sites=data.Directory.Where(e=>e.Id==0 && e.Url.Contains("gamemaps.com")).ToArray();
            var currentSites=sites.Intersect(priority).ToArray();
            var otherSites=sites.Except(currentSites).ToArray();
            // Keep part of each round for the directory even when the current list is long.
            const int siteLimit=5;
            var currentBatch=NextSites(currentSites,Math.Max(3,siteLimit-otherSites.Length),ref data.PrioritySiteCursor);
            var otherBatch=NextSites(otherSites,siteLimit-currentBatch.Length,ref data.SiteCursor);
            foreach(var item in currentBatch.Concat(otherBatch)){
                try{
                    var html=Encoding.UTF8.GetString(fetch(item.Url));
                    if(html.Length<1000 || html.IndexOf("</title>",StringComparison.OrdinalIgnoreCase)<0)
                        throw new InvalidDataException();
                    item.PageVerified=MapCatalog.VerifyWebsite(item,html);
                }
                catch(Exception){data.SitePending=true;}
            }
        }
        internal Status Run(DateTime now,string[] currentMaps){
            reviewed.Clear();
            state.LastAttempt=now.Ticks;
            Save(state);
            // Work on a private copy. A failed query cannot publish a half-built
            // index or advance the last successful scan time.
            var data=json.Deserialize<State>(json.Serialize(state));
            if(data.Window==0){
                data.Window=Unix(now);
                data.NewPage=data.UpdatedPage=1;
            }
            data.SitePending=!ReadDirectory(data);
            data.NewPage=ReadPages(data,1,data.NewPage);
            data.UpdatedPage=ReadPages(data,19,data.UpdatedPage);
            Review(data,currentMaps);
            // Dependencies have their own durable queue. A particularly large
            // asset tree must not stall discovery of tomorrow's campaigns.
            bool more=data.NewPage!=0 || data.UpdatedPage!=0;
            if(!more){data.LastSuccess=data.Window;data.Window=0;}
            // Drop old, unrelated tag hits; preserve directory releases and all
            // reachable dependencies even when those assets have no campaign tag.
            if(data.Items.Count>4000){
                var retain=new HashSet<ulong>(data.Directory.Where(e=>e.Id!=0).Select(e=>e.Id));
                foreach(var entry in data.Items.Values.OrderByDescending(x=>x.Updated).Take(2500))
                    retain.Add(entry.Id);
                var queue=new Queue<ulong>(retain);
                while(queue.Count!=0){
                    WorkshopItem entry;
                    if(!data.Items.TryGetValue(queue.Dequeue().ToString(),out entry))continue;
                    foreach(var child in entry.Children)if(retain.Add(child))queue.Enqueue(child);
                }
                foreach(var key in data.Items.Keys.ToArray())
                    if(!retain.Contains(data.Items[key].Id))data.Items.Remove(key);
            }
            var index=Build(data);
            Save(data);
            state=data;
            Index=index;
            GroupDirectory=MapCatalog.GroupDirectory(data.Directory);
            return more || data.Pending.Count>0?Status.Partial:data.SitePending?Status.SitesOffline:Status.Updated;
        }
    }
}
