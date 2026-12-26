using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;

internal static partial class Probe {
    // Steamworks SDK 1.53, ISteamUGC016, Windows x86. All Steam calls stay on the
    // same thread as the server list. The catalog worker only waits for copies.
    sealed class WorkshopQuery : IDisposable {
        [DllImport(Api,CallingConvention=C)] static extern IntPtr SteamAPI_SteamUGC_v016();
        [DllImport(Api,CallingConvention=C)] static extern ulong SteamAPI_ISteamUGC_CreateQueryAllUGCRequestPage(IntPtr api,int order,int type,uint creator,uint consumer,uint page);
        [DllImport(Api,CallingConvention=C)] static extern ulong SteamAPI_ISteamUGC_CreateQueryUGCDetailsRequest(IntPtr api,ulong[] ids,uint count);
        [DllImport(Api,CallingConvention=C)] static extern byte SteamAPI_ISteamUGC_AddRequiredTag(IntPtr api,ulong query,string tag);
        [DllImport(Api,CallingConvention=C)] static extern byte SteamAPI_ISteamUGC_SetReturnLongDescription(IntPtr api,ulong query,byte value);
        [DllImport(Api,CallingConvention=C)] static extern byte SteamAPI_ISteamUGC_SetReturnChildren(IntPtr api,ulong query,byte value);
        [DllImport(Api,CallingConvention=C)] static extern ulong SteamAPI_ISteamUGC_SendQueryUGCRequest(IntPtr api,ulong query);
        [DllImport(Api,CallingConvention=C)] static extern byte SteamAPI_ISteamUtils_IsAPICallCompleted(IntPtr api,ulong call,out byte failed);
        [DllImport(Api,CallingConvention=C)] static extern byte SteamAPI_ISteamUtils_GetAPICallResult(IntPtr api,ulong call,IntPtr buffer,int size,int callback,out byte failed);
        [DllImport(Api,CallingConvention=C)] static extern byte SteamAPI_ISteamUGC_GetQueryUGCResult(IntPtr api,ulong query,uint index,IntPtr buffer);
        [DllImport(Api,CallingConvention=C)] static extern byte SteamAPI_ISteamUGC_GetQueryUGCChildren(IntPtr api,ulong query,uint index,[Out] ulong[] ids,uint count);
        [DllImport(Api,CallingConvention=C)] static extern byte SteamAPI_ISteamUGC_ReleaseQueryUGCRequest(IntPtr api,ulong query);

        [StructLayout(LayoutKind.Explicit,Size=280)]
        struct Completion {
            [FieldOffset(0)] public ulong Handle;
            [FieldOffset(8)] public int Result;
            [FieldOffset(12)] public int Count;
            [FieldOffset(16)] public int Total;
        }
        [StructLayout(LayoutKind.Explicit,Size=9776)]
        struct Details {
            [FieldOffset(0)] public ulong Id;
            [FieldOffset(8)] public int Result;
            [FieldOffset(12)] public int Type;
            [FieldOffset(20)] public uint App;
            [FieldOffset(8168)] public uint Created;
            [FieldOffset(8172)] public uint Updated;
            [FieldOffset(8180)] public int Visibility;
            [FieldOffset(8184)] public byte Banned;
            [FieldOffset(9768)] public int Children;
        }
        static string Text(IntPtr address,int offset,int size){
            var bytes=new byte[size];
            Marshal.Copy(IntPtr.Add(address,offset),bytes,0,size);
            int end=Array.IndexOf(bytes,(byte)0);
            return Encoding.UTF8.GetString(bytes,0,end<0?size:end);
        }
        internal sealed class Batch {
            internal readonly List<WorkshopItem> Items=new List<WorkshopItem>();
            internal readonly HashSet<ulong> Unavailable=new HashSet<ulong>();
            internal int Total;
        }
        sealed class Request {
            internal int Order,Page;
            internal ulong[] Ids;
            internal readonly TaskCompletionSource<Batch> Result=new TaskCompletionSource<Batch>();
            internal readonly Stopwatch Timer=Stopwatch.StartNew();
        }
        readonly object gate=new object();
        Request pending;
        bool disposed;
        ulong handle,call;
        IntPtr api,utils;
        internal Batch Read(int order,int page,ulong[] ids){
            var request=new Request{Order=order,Page=page,Ids=ids};
            lock(gate){
                if(disposed || pending!=null)throw new InvalidOperationException("Workshop unavailable");
                pending=request;
            }
            return request.Result.Task.GetAwaiter().GetResult();
        }
        void Start(Request request){
            api=SteamAPI_SteamUGC_v016();
            utils=SteamAPI_SteamUtils_v010();
            if(api==IntPtr.Zero || utils==IntPtr.Zero)throw new InvalidOperationException();
            handle=request.Ids==null
                ?SteamAPI_ISteamUGC_CreateQueryAllUGCRequestPage(api,request.Order,0,550,550,(uint)request.Page)
                :SteamAPI_ISteamUGC_CreateQueryUGCDetailsRequest(api,request.Ids,(uint)request.Ids.Length);
            if(handle==0 || handle==ulong.MaxValue)throw new InvalidOperationException();
            if((request.Ids==null && SteamAPI_ISteamUGC_AddRequiredTag(api,handle,"Campaigns")==0) ||
               SteamAPI_ISteamUGC_SetReturnLongDescription(api,handle,1)==0 ||
               SteamAPI_ISteamUGC_SetReturnChildren(api,handle,1)==0)throw new InvalidOperationException();
            call=SteamAPI_ISteamUGC_SendQueryUGCRequest(api,handle);
            if(call==0)throw new InvalidOperationException();
        }
        Batch Finish(){
            IntPtr buffer=Marshal.AllocHGlobal(16384);
            try{
                byte failure;
                if(SteamAPI_ISteamUtils_GetAPICallResult(utils,call,buffer,280,3401,out failure)==0 || failure!=0)
                    throw new InvalidOperationException();
                var result=(Completion)Marshal.PtrToStructure(buffer,typeof(Completion));
                if(result.Handle!=handle || result.Result!=1 || result.Count<0 || result.Count>50)
                    throw new InvalidOperationException();
                var batch=new Batch{Total=result.Total};
                for(uint i=0;i<result.Count;i++){
                    if(SteamAPI_ISteamUGC_GetQueryUGCResult(api,handle,i,buffer)==0)throw new InvalidOperationException();
                    var info=(Details)Marshal.PtrToStructure(buffer,typeof(Details));
                    if(info.Result!=1 || info.App!=550 || info.Banned!=0 || info.Visibility!=0){
                        batch.Unavailable.Add(info.Id);
                        continue;
                    }
                    if(info.Id==0 || info.Children<0 || info.Children>1024 || info.Updated<info.Created)
                        throw new InvalidOperationException();
                    var children=new ulong[info.Children];
                    if(children.Length!=0 && SteamAPI_ISteamUGC_GetQueryUGCChildren(api,handle,i,children,(uint)children.Length)==0)
                        throw new InvalidOperationException();
                    batch.Items.Add(new WorkshopItem{Id=info.Id,Type=info.Type,Created=info.Created,Updated=info.Updated,
                        Title=Text(buffer,24,129),Body=Text(buffer,153,8000),Tags=Text(buffer,8187,1025),Children=children});
                }
                return batch;
            }finally{Marshal.FreeHGlobal(buffer);}
        }
        void Release(){
            if(handle!=0 && handle!=ulong.MaxValue)SteamAPI_ISteamUGC_ReleaseQueryUGCRequest(api,handle);
            handle=call=0;
        }
        internal void Pump(){
            Request request;
            lock(gate)request=pending;
            if(request==null)return;
            Batch batch=null;
            Exception error=null;
            try{
                if(request.Timer.ElapsedMilliseconds>15000)throw new TimeoutException();
                if(call==0)Start(request);
                byte failed;
                if(SteamAPI_ISteamUtils_IsAPICallCompleted(utils,call,out failed)==0)return;
                if(failed!=0)throw new InvalidOperationException();
                batch=Finish();
            }catch(Exception ex){error=ex;}
            Release();
            lock(gate)pending=null;
            if(error!=null)request.Result.SetException(error);else request.Result.SetResult(batch);
        }
        internal void Interrupt(){
            lock(gate){
                Release();
                if(pending!=null)pending.Result.TrySetCanceled();
                pending=null;
            }
        }
        public void Dispose(){
            lock(gate)disposed=true;
            Interrupt();
        }
    }
}
