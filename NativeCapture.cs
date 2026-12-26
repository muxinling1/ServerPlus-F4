using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Diagnostics;

internal static partial class Probe {
    static int LiveNative(string parent){
        int pid;
        if(!Int32.TryParse(parent,out pid)||pid<=0)return 1;
        string prefix=@"Local\ServerPlus13."+pid+".";
        try{
            using(var owner=Process.GetProcessById(pid))
            using(var state=EventWaitHandle.OpenExisting(prefix+"state"))
            using(var full=EventWaitHandle.OpenExisting(prefix+"full"))
            using(var cached=EventWaitHandle.OpenExisting(prefix+"cached"))
            using(var done=EventWaitHandle.OpenExisting(prefix+"done"))
            using(var stop=EventWaitHandle.OpenExisting(prefix+"stop")){
                var order=new List<ulong>();
                var known=new Dictionary<ulong,Entry>();
                var misses=new Dictionary<ulong,byte>();
                var batch=new Dictionary<ulong,Entry>();
                string scope=null;
                byte[] cacheScope=null;
#if F4_PACKAGE
                string path=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"data","servers-v017.snapshot");
#else
                string path=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"native-work","out","servers-v017.snapshot");
#endif
                var loading=System.Threading.Tasks.Task.Factory.StartNew(()=>new MapCatalog(Environment.CurrentDirectory));
                PreviewWorker preview=null;
                using(var workshop=new WorkshopQuery()){
                OnGroups=groups=>{
                    string next=Snapshot.Scope(groups);
                    bool first=scope==null;
                    if(next!=scope){scope=next;known.Clear();order.Clear();misses.Clear();}
                    cacheScope=FirstScreen.Scope(next);
                    if(first && FirstScreen.Restore(path,cacheScope))cached.Set();
                    if(preview==null){
                        preview=new PreviewWorker(loading.Result,prefix);
                        preview.Start(workshop,Path.GetDirectoryName(path));
                    }
                };
                Publish=(items,total,ok,fail)=>{foreach(var e in items)batch[e.Key]=e;};
                RoundComplete=code=>{
                    if(code!=0 && code!=11)throw new InvalidDataException();
                    new MissingReplies(batch).Retry(known,stop);
                    if(batch.Count==0 && known.Count==0)throw new InvalidDataException();
                    foreach(var e in batch.Values.OrderBy(e=>e.Name,StringComparer.OrdinalIgnoreCase).ThenBy(e=>e.Key)){
                        if(!known.ContainsKey(e.Key)){
                            if(order.Count>=1024)continue;
                            order.Add(e.Key);
                        }
                        known[e.Key]=e;
                    }
                    var catalog=loading.Result;
                    preview.SetRows(order.Select(key=>known[key].Map).Distinct(StringComparer.OrdinalIgnoreCase).ToArray());
                    byte[] liveSheet;
                    using(var data=new MemoryStream())
                    using(var writer=new BinaryWriter(data)){
                        writer.Write(0x44505353);writer.Write(order.Count);
                        FixedText(writer,DateTime.Now.ToString("MM-dd HH:mm:ss"),32);
                        foreach(ulong key in order){
                            var e=known[key];bool live=batch.ContainsKey(key);
                            FixedText(writer,e.Name.Length==0?"未命名服务器":e.Name,96);
                            FixedText(writer,catalog.Lookup(e.Map).Label,96);
                            FixedText(writer,live?e.Players:"—",16);FixedText(writer,live?e.Ping:"未响应",16);
                            writer.Write((uint)(key>>16));writer.Write((ushort)key);writer.Write(live);
                            byte previous;misses.TryGetValue(key,out previous);
                            misses[key]=MissCount(previous,live);
                            writer.Write(misses[key]);
                            FixedText(writer,e.Map,48);
                            writer.Write((byte)TagsMode(e.Tags));writer.Write(e.Password);
                            writer.Write((ushort)Math.Min(65535,Math.Max(0,e.Bots)));
                        }
                        writer.Flush();
                        liveSheet=data.ToArray();
                        FirstScreen.Publish(path,ProtectedData.Protect(liveSheet,null,DataProtectionScope.CurrentUser));
                    }
                    done.Set();
                    FirstScreen.Save(path,liveSheet,cacheScope);
                    var idle=Stopwatch.StartNew();
                    var handles=new WaitHandle[]{stop,full,state};
                    using(var rules=RuleReader.TryOpen(prefix)){
                        while(!owner.HasExited && idle.Elapsed.TotalSeconds<100){
                            int cmd=WaitHandle.WaitAny(handles,100);
                            if(cmd==WaitHandle.WaitTimeout){
                                if(preview.Visible)idle.Restart();
                                SteamAPI_RunCallbacks();
                                workshop.Pump();
                                if(rules!=null)rules.Pump(batch);
                                continue;
                            }
                            if(cmd==0)break;
                            if(cmd==1)workshop.Interrupt();
                            batch.Clear();rediscover=cmd==1;wake.Set();return;
                        }
                    }
                    workshop.Interrupt();
                    Stopping=true;
                };
                int result;
                do{result=Execute(new[]{"list"});}while(result==-2 && !Stopping && !owner.HasExited);
                return Stopping?0:result;
                }
            }
        }catch(Exception){return 16;}
    }
    static void FixedText(BinaryWriter writer,string text,int size){
        text=(text??"").Replace('\0',' ').Replace('\r',' ').Replace('\n',' ');
        if(text.Length>=size)text=text.Substring(0,size-1);
        writer.Write(Encoding.Unicode.GetBytes(text.PadRight(size,'\0')));
    }
    static int CaptureNative(){
        try{
            var rows=new Dictionary<ulong,Entry>();
            OnGroups=groups=>{};
            Publish=(batch,total,replied,failed)=>{foreach(var entry in batch)rows[entry.Key]=entry;};
            int result=-1;
            RoundComplete=code=>{result=code;Stopping=true;};
            int status=Execute(new[]{"list"});
            if(result!=0 || rows.Count==0)return status==0?11:status;
            var catalog=new MapCatalog(Environment.CurrentDirectory);
            var list=rows.Values.OrderBy(e=>e.Name,StringComparer.OrdinalIgnoreCase).ThenBy(e=>e.Key).Take(1024).ToList();
            string path=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"native-work","out","servers.snapshot");
            using(var data=new MemoryStream())
            using(var writer=new BinaryWriter(data)){
                writer.Write(0x39505353);writer.Write(list.Count);
                FixedText(writer,DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss"),32);
                foreach(var entry in list){
                    FixedText(writer,entry.Name.Length==0?"未命名服务器":entry.Name,96);
                    FixedText(writer,catalog.Lookup(entry.Map).Label,96);
                    FixedText(writer,entry.Players,16);FixedText(writer,entry.Ping,16);
                }
                writer.Flush();
                var temp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
                File.WriteAllBytes(temp,ProtectedData.Protect(data.ToArray(),null,DataProtectionScope.CurrentUser));
                if(File.Exists(path))File.Replace(temp,path,null);else File.Move(temp,path);
            }
            return 0;
        }catch(Exception){return 16;}
    }
}
