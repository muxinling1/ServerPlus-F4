using System;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Text;
using System.Threading;
using System.Drawing;
using System.Drawing.Imaging;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

internal static partial class Probe {
    sealed class PreviewWorker {
        MapCatalog catalog;
        readonly object catalogLock=new object();
        int catalogRevision;
        readonly string prefix;
        readonly CoverCache cache=new CoverCache(48);
        const int Pixels=256*128*4, Size=1024+Pixels;
        const int EnglishCapacityOffset=1016, AvailabilityOffset=1020, EnglishChars=128;
        const int GroupOffset=Size+EnglishChars*2, GroupBytes=516;
        const int CatalogOffset=GroupOffset+GroupBytes, CatalogSize=20+1024*288;
        const int LinksOffset=CatalogOffset+CatalogSize, LinkBytes=548, LinkFormat=0x314b4e4c;
        static bool HasLinks(MemoryMappedViewAccessor view){
            return view.Capacity>=LinksOffset+LinkBytes && view.ReadInt32(LinksOffset)==LinkFormat;
        }
        static string ReadText(MemoryMappedViewAccessor view,int offset,int chars){
            var bytes=new byte[chars*2];
            view.ReadArray(offset,bytes,0,bytes.Length);
            return Encoding.Unicode.GetString(bytes).Split('\0')[0];
        }
        volatile string[] rows=new string[0];
        MapUpdate updater;
        Task<MapUpdate.Status> updating;
        readonly Semaphore network=new Semaphore(2,2);
        internal volatile bool Visible;
        public PreviewWorker(MapCatalog c,string p){catalog=c;prefix=p;}
        public void Start(WorkshopQuery workshop,string folder){
            updater=new MapUpdate(folder,workshop.Read,MapCatalog.GetPublic);
            catalog.online=updater.Index;
            var worker=new Thread(Loop);worker.IsBackground=true;worker.Start();
        }
        public void SetRows(string[] maps){rows=maps;}
        void PublishLabels(MemoryMappedViewAccessor view,string[] maps){
            using(var data=new MemoryStream())
            using(var writer=new BinaryWriter(data)){
                foreach(string raw in maps){
                    FixedText(writer,raw,48);
                    FixedText(writer,catalog.Lookup(raw).Label,96);
                }
                var bytes=data.ToArray();
                int next=unchecked((view.ReadInt32(CatalogOffset+12)&~1)+2);
                if(next==0)next=2;
                view.Write(CatalogOffset+12,next-1);
                Thread.MemoryBarrier();
                view.WriteArray(CatalogOffset+20,bytes,0,bytes.Length);
                view.Write(CatalogOffset+16,maps.Length);
                Thread.MemoryBarrier();
                view.Write(CatalogOffset+12,next);
            }
        }
        string[] publishedRows;
        bool UpdateCatalog(MemoryMappedViewAccessor view){
            if(updater==null || view.Capacity<CatalogOffset+CatalogSize)return false;
            var current=rows;
            bool changed=false;
            if(updating!=null && updating.IsCompleted){
                var status=updating.IsFaulted || updating.IsCanceled?MapUpdate.Status.Failed:updating.Result;
                if(updating.IsFaulted)GC.KeepAlive(updating.Exception);
                updating=null;
                if(status!=MapUpdate.Status.Failed){
                    catalog.online=updater.Index;
                    changed=true;
                }
                view.Write(CatalogOffset+8,(int)status);
            }
            if(changed || publishedRows!=current){
                PublishLabels(view,current);
                publishedRows=current;
            }
            int request=view.ReadInt32(CatalogOffset);
            bool manual=request!=view.ReadInt32(CatalogOffset+4);
            if(updating==null && (manual || (current.Length!=0 && Visible && updater.Due(DateTime.UtcNow)))){
                view.Write(CatalogOffset+8,(int)MapUpdate.Status.Updating);
                if(manual)view.Write(CatalogOffset+4,request);
                updating=Task.Factory.StartNew(()=>updater.Run(DateTime.UtcNow,current));
            }
            return changed;
        }
        static byte[] Raster(Image src){
            using(var image=new Bitmap(256,128,PixelFormat.Format32bppArgb)){
                using(var g=Graphics.FromImage(image)){
                    g.Clear(Color.FromArgb(20,24,27));
                    double s=Math.Min(256.0/src.Width,128.0/src.Height);
                    int w=Math.Max(1,(int)(s*src.Width)),h=Math.Max(1,(int)(s*src.Height));
                    g.DrawImage(src,(256-w)/2,(128-h)/2,w,h);
                }
                var rect=image.LockBits(new Rectangle(0,0,256,128),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                byte[] bytes=new byte[Pixels];
                try{Marshal.Copy(rect.Scan0,bytes,0,bytes.Length);}finally{image.UnlockBits(rect);}
                for(int i=0;i<bytes.Length;i+=4){byte b=bytes[i];bytes[i]=bytes[i+2];bytes[i+2]=b;}
                return bytes;
            }
        }
        string PictureKey(MapInfo map){
            return map.Code!="" && catalog.textures.ContainsKey(map.Code)?"vtf:"+catalogRevision+":"+map.Code:map.Cover;
        }
        byte[] Picture(MapInfo map){
            string key=PictureKey(map);
            if(key=="")return null;
            byte[] result=cache.Get(key);
            if(result!=null)return result;
            byte[] vtf;
            if(map.Code!="" && catalog.textures.TryGetValue(map.Code,out vtf)){
                using(var bitmap=Browser.DecodeVtf(vtf)){if(bitmap!=null)result=Raster(bitmap);}
            }else if(map.Cover!=""){
                using(var data=new MemoryStream(MapCatalog.GetPublic(map.Cover)))
                using(var img=Image.FromStream(data,false,true)){
                    if(img.Width<=4096 && img.Height<=4096)result=Raster(img);
                }
            }
            cache.Put(key,result);
            return result;
        }
        static void Reply(MemoryMappedViewAccessor view,int seq,MapInfo map,MapAvailability availability,byte[] pixels,int state){
            if(view.ReadInt32(0)!=seq)return;
            using(var data=new MemoryStream())
            using(var writer=new BinaryWriter(data)){
                writer.Write(state);
                FixedText(writer,map.Title,96);FixedText(writer,map.Chapter,80);
                FixedText(writer,map.Author==""?"未提供":map.Author,80);
                FixedText(writer,map.Source,56);FixedText(writer,MapCatalog.InstallLabel(availability,map),48);
                FixedText(writer,map.Url,80);
                writer.Flush();byte[] b=data.ToArray();
                view.Write(128,0);Thread.MemoryBarrier();
                view.WriteArray(132,b,0,b.Length);
                view.Write(AvailabilityOffset,(int)availability);
                if(HasLinks(view)){
                    data.SetLength(0);
                    bool split=map.Parts!=null && map.Url==map.Parts[0];
                    FixedText(writer,split?map.Parts[1]:"",80);
                    FixedText(writer,split?map.Parts[2]:"",80);
                    b=data.ToArray();
                    view.WriteArray(LinksOffset+228,b,0,b.Length);
                }
                if(pixels!=null)view.WriteArray(1024,pixels,0,Pixels);
                if(view.Capacity>=Size+EnglishChars*2){
                    data.SetLength(0);
                    FixedText(writer,map.EnglishName,EnglishChars);
                    b=data.ToArray();
                    view.WriteArray(Size,b,0,b.Length);
                }
                Thread.MemoryBarrier();view.Write(128,seq);
            }
        }
        void Loop(){
            try{
                using(var mm=MemoryMappedFile.OpenExisting(prefix+"preview"))
                using(var view=mm.CreateViewAccessor(0,PreviewSize(mm))){
                    int last=0;
                    if(view.Capacity>=CatalogOffset+CatalogSize)view.Write(CatalogOffset+8,0);
                    while(!Stopping){
                        Thread.Sleep(90);
                        Visible=unchecked((uint)(Environment.TickCount-view.ReadInt32(4)))<3000;
                        if(UpdateCatalog(view))last=0;
                        int seq=view.ReadInt32(0);
                        if(!Visible || seq==0 || seq==last)continue;
                        string raw=ReadText(view,8,48);
                        string campaign="",title="",website="",version="";
                        int chapter=0;
                        if(view.Capacity>=GroupOffset+GroupBytes){
                            var group=new byte[GroupBytes];
                            view.ReadArray(GroupOffset,group,0,group.Length);
                            campaign=Encoding.Unicode.GetString(group,0,256).Split('\0')[0];
                            title=Encoding.Unicode.GetString(group,256,256).Split('\0')[0];
                            chapter=BitConverter.ToInt32(group,512);
                        }
                        if(HasLinks(view)){
                            website=ReadText(view,LinksOffset+4,80);
                            version=ReadText(view,LinksOffset+164,32);
                        }
                        if(view.ReadInt32(0)!=seq)continue;
                        last=seq;
                        if(catalog.FilesChanged()){
                            var updated=new MapCatalog(Environment.CurrentDirectory);
                            lock(catalogLock){
                                updated.remote=catalog.remote;
                                updated.online=catalog.online;
                                catalog=updated;
                                catalogRevision++;
                            }
                        }
                        var map=catalog.LookupGroup(raw,campaign,title,chapter,website,version);
                        var availability=catalog.Availability(raw,map);
                        string imageKey=PictureKey(map);
                        var hit=cache.Get(imageKey);
                        if(hit!=null){
                            lock(view)Reply(view,seq,map,availability,hit,2);
                            continue;
                        }
                        bool pending=imageKey!="";
                        lock(view)Reply(view,seq,map,availability,null,pending?1:0);
                        if(imageKey=="")continue;
                        Thread.Sleep(175);
                        if(view.ReadInt32(0)!=seq)continue;
                        if(map.Code=="" || !catalog.textures.ContainsKey(map.Code)){
                            ThreadPool.QueueUserWorkItem(delegate{
                                network.WaitOne();
                                try{
                                    if(Stopping || view.ReadInt32(0)!=seq)return;
                                    byte[] remote=null;
                                    try{remote=Picture(map);}catch(Exception){}
                                    lock(view){
                                        Reply(view,seq,map,availability,remote,remote==null?0:2);
                                    }
                                }catch(ObjectDisposedException){}
                                finally{network.Release();}
                            });
                        }else{
                            byte[] pixels=null;
                            try{pixels=Picture(map);}catch(Exception){}
                            lock(view)Reply(view,seq,map,availability,pixels,pixels==null?0:2);
                        }
                    }
                }
            }catch(Exception){Visible=false;}
        }
        static int PreviewSize(MemoryMappedFile mapping){
            using(var header=mapping.CreateViewAccessor(0,1024)){
                uint capacity=header.ReadUInt32(EnglishCapacityOffset);
                if(capacity==0x20080)return 0;
                if(capacity==0x10080)return GroupOffset+GroupBytes;
                return capacity==EnglishChars?GroupOffset:Size;
            }
        }
    }
}
