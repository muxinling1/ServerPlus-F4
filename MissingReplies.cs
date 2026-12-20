using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;

internal static partial class Probe {
    [DllImport(Api,CallingConvention=C)]
    static extern int SteamAPI_ISteamMatchmakingServers_PingServer(IntPtr api,uint ip,ushort port,IntPtr receiver);
    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    delegate void PingOk(IntPtr self,IntPtr row);

    // A single x86 response vtable is shared by the requests in one Steam callback loop.
    sealed class MissingReplies {
        readonly Dictionary<IntPtr,ulong> targets=new Dictionary<IntPtr,ulong>();
        readonly Dictionary<IntPtr,int> pending=new Dictionary<IntPtr,int>();
        readonly Dictionary<ulong,Entry> batch;
        public MissingReplies(Dictionary<ulong,Entry> current){batch=current;}
        void Responded(IntPtr self,IntPtr row){
            ulong key;
            if(!pending.Remove(self) || !targets.TryGetValue(self,out key) || row==IntPtr.Zero)return;
            try{
                Entry e=ReadEntry(row);
                if(e.Key==key)batch[key]=e;
            }catch(System.IO.InvalidDataException){ /* Ignore an incompatible game reply. */ }
        }
        static bool StopRequested(EventWaitHandle stop,int milliseconds){
            if(!stop.WaitOne(milliseconds))return false;
            stop.Set(); // Leave the auto-reset signal for the owner loop.
            return true;
        }
        public void Retry(Dictionary<ulong,Entry> known,EventWaitHandle stop){
            if(known.Count==0)return;
            var missing=new List<Entry>();
            foreach(var e in known.Values)if(!batch.ContainsKey(e.Key) && e.QueryPort!=0)missing.Add(e);
            if(missing.Count==0 || StopRequested(stop,0))return;
            IntPtr api=SteamAPI_SteamMatchmakingServers_v002();
            if(api==IntPtr.Zero)return;
            PingOk ok=Responded;
            RuleEnd fail=delegate(IntPtr self){pending.Remove(self);};
            IntPtr table=Marshal.AllocHGlobal((2+missing.Count)*IntPtr.Size);
            try{
                Marshal.WriteIntPtr(table,Marshal.GetFunctionPointerForDelegate(ok));
                Marshal.WriteIntPtr(table,IntPtr.Size,Marshal.GetFunctionPointerForDelegate(fail));
                var clock=Stopwatch.StartNew();
                for(int i=0;i<missing.Count && !StopRequested(stop,0);i++){
                    Entry e=missing[i];
                    IntPtr self=IntPtr.Add(table,(2+i)*IntPtr.Size);
                    Marshal.WriteIntPtr(self,table);
                    targets.Add(self,e.Key);
                    pending.Add(self,-1);
                    int id=SteamAPI_ISteamMatchmakingServers_PingServer(api,(uint)(e.Key>>16),e.QueryPort,self);
                    if(id==-1)pending.Remove(self);
                    else if(pending.ContainsKey(self))pending[self]=id;
                }
                // One shared deadline, never a timeout per server.
                while(pending.Count>0 && clock.ElapsedMilliseconds<1500 && !StopRequested(stop,15))
                    SteamAPI_RunCallbacks();
            }finally{
                foreach(int id in new List<int>(pending.Values))
                    if(id!=-1)SteamAPI_ISteamMatchmakingServers_CancelServerQuery(api,id);
                Marshal.FreeHGlobal(table);
                GC.KeepAlive(ok);GC.KeepAlive(fail);
            }
        }
    }
    static byte MissCount(byte previous,bool live){
        return live?(byte)0:(byte)Math.Min(3,previous+1);
    }
}
