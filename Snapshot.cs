using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Windows.Forms;

internal static partial class Probe {
    static class Snapshot {
        public static readonly string PathName=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"servers-v005.cache");
        public static string Scope(List<uint> groups){
            var sorted=new List<uint>(groups);sorted.Sort();
            using(var hash=SHA256.Create())
                return Convert.ToBase64String(hash.ComputeHash(Encoding.ASCII.GetBytes(String.Join(",",sorted))));
        }
        public static byte[] Encode(string scope,List<Entry> list){
            using(var memory=new MemoryStream())
            using(var writer=new BinaryWriter(memory,Encoding.UTF8)){
                writer.Write("SSP5");writer.Write(scope);writer.Write(list.Count);
                foreach(var e in list){
                    writer.Write(e.Key);writer.Write(e.Updated);writer.Write(e.Name);writer.Write(e.Map);
                }
                writer.Flush();
                return ProtectedData.Protect(memory.ToArray(),null,DataProtectionScope.CurrentUser);
            }
        }
        public static List<Entry> Decode(string scope,byte[] bytes){
            var list=new List<Entry>();
            using(var reader=new BinaryReader(new MemoryStream(ProtectedData.Unprotect(bytes,null,DataProtectionScope.CurrentUser)))){
                if(reader.ReadString()!="SSP5" || reader.ReadString()!=scope)return list;
                int count=reader.ReadInt32();
                if(count<0 || count>10000)throw new InvalidDataException();
                var now=DateTime.UtcNow;
                for(int i=0;i<count;i++){
                    var e=new Entry{Key=reader.ReadUInt64(),Updated=reader.ReadInt64(),Name=reader.ReadString(),Map=reader.ReadString(),Players="—",Ping="—"};
                    if(e.Updated<now.AddDays(-7).Ticks || e.Updated>now.AddMinutes(5).Ticks)continue;
                    uint ip=(uint)(e.Key>>16);
                    e.Address=String.Format("{0}.{1}.{2}.{3}:{4}",ip>>24,(ip>>16)&255,(ip>>8)&255,ip&255,e.Key&65535);
                    list.Add(e);
                }
            }
            return list;
        }
        public static void Write(string scope,List<Entry> list){
            string temp=PathName+"."+Guid.NewGuid().ToString("N")+".tmp";
            File.WriteAllBytes(temp,Encode(scope,list));
            if(File.Exists(PathName))File.Replace(temp,PathName,null);else File.Move(temp,PathName);
        }
    }
    sealed partial class Browser {
        string cacheScope;
        readonly Dictionary<ulong,Entry> entries=new Dictionary<ulong,Entry>();
        void Restore(string scope){
            if(scope==cacheScope)return;
            cacheScope=scope;cacheNote="";
            rows.Clear();entries.Clear();rawMaps.Clear();table.Rows.Clear();
            ClearDetails();
            try{
                var file=new FileInfo(Snapshot.PathName);
                if(!file.Exists || file.Length>4194304)return;
                var list=Snapshot.Decode(scope,File.ReadAllBytes(file.FullName));
                if(list.Count==0)return;
                table.SuspendLayout();
                try{foreach(var item in list)PutRow(item,true);}
                finally{table.ResumeLayout();}
                PinIfNeeded();ApplyFilters();
                cacheNote="读取缓存 "+list.Count+" 台";
                summary.Text=cacheNote+"    ·    正在核对最新状态";
            }catch(Exception){cacheNote="缓存不可用，已跳过";}
        }
        void SaveSnapshot(){
            if(testing || cacheScope==null || seen.Count==0)return;
            var sorted=new List<Entry>();
            foreach(DataGridViewRow row in table.Rows){
                var entry=entries[(ulong)row.Tag];
                if(entry.Updated>=DateTime.UtcNow.AddDays(-7).Ticks)sorted.Add(entry);
            }
            try{Snapshot.Write(cacheScope,sorted);}
            catch(Exception){cacheNote="缓存写入失败";}
        }
        void PutRow(Entry item,bool cached){
            DataGridViewRow row;
            if(!rows.TryGetValue(item.Key,out row)){
                row=table.Rows[table.Rows.Add()];rows.Add(item.Key,row);row.Tag=item.Key;
            }
            entries[item.Key]=item;rawMaps[item.Key]=item.Map;
            row.SetValues(item.Name.Length==0?item.Address:item.Name,catalog.Lookup(item.Map).Label,item.Players,item.Ping,cached?"上次记录":"已响应");
            DrawStar(row);
            row.Cells[1].ToolTipText=item.Map;
            row.Cells[0].ToolTipText=item.Address;
            row.Cells[4].ToolTipText="上次响应 "+new DateTime(item.Updated,DateTimeKind.Utc).ToLocalTime().ToString("MM-dd HH:mm:ss");
            row.DefaultCellStyle.ForeColor=cached?Muted:Ink;row.Cells[4].Style.ForeColor=cached?Muted:Teal;
        }
        bool TestCache(){
            var data=new List<Entry>{new Entry{Key=12,Name="旧记录",Map="old",Updated=DateTime.UtcNow.AddDays(-8).Ticks},entries[40],entries[1]};
            var packed=Snapshot.Encode("test",data);
            var fresh=Snapshot.Decode("test",packed);
            return fresh.Count==2 && fresh[0].Key==40 && fresh[1].Key==1 && fresh[0].Players=="—"
                && fresh[0].Map==entries[40].Map && Snapshot.Decode("other",packed).Count==0;
        }
    }
}
