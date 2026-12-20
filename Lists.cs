using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

internal static partial class Probe {
    [DllImport(Api, CallingConvention=C)] static extern void SteamAPI_RunCallbacks();
    [DllImport(Api, CallingConvention=C)] static extern IntPtr SteamAPI_SteamMatchmakingServers_v002();
    [DllImport(Api, CallingConvention=C)] static extern IntPtr SteamAPI_ISteamMatchmakingServers_RequestInternetServerList(IntPtr api,uint app,ref IntPtr filters,uint count,IntPtr callback);
    [DllImport(Api, CallingConvention=C)] static extern void SteamAPI_ISteamMatchmakingServers_ReleaseRequest(IntPtr api,IntPtr request);
    [DllImport(Api, CallingConvention=C)] static extern int SteamAPI_ISteamMatchmakingServers_GetServerCount(IntPtr api,IntPtr request);
    [DllImport(Api, CallingConvention=C)] static extern IntPtr SteamAPI_ISteamMatchmakingServers_GetServerDetails(IntPtr api,IntPtr request,int index);
    [DllImport(Api, CallingConvention=C)] static extern IntPtr SteamAPI_gameserveritem_t_GetName(IntPtr item);
    [DllImport(Api, CallingConvention=C)] static extern uint SteamAPI_servernetadr_t_GetIP(IntPtr addr);
    [DllImport(Api, CallingConvention=C)] static extern ushort SteamAPI_servernetadr_t_GetConnectionPort(IntPtr addr);

    // ISteamMatchmakingServerListResponse on Windows x86. Keep delegates alive through ReleaseRequest.
    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    delegate void Notify(IntPtr self,IntPtr request,int value);
    static string ServerName(IntPtr row){
        IntPtr ptr=SteamAPI_gameserveritem_t_GetName(row);
        if(ptr==IntPtr.Zero) return "";
        return CleanText(ptr,64);
    }
    static string CleanText(IntPtr ptr,int limit){
        int n=0;
        while(n<limit && Marshal.ReadByte(ptr,n)!=0)n++;
        byte[] bytes=new byte[n]; Marshal.Copy(ptr,bytes,0,n);
        return System.Text.RegularExpressions.Regex.Replace(Encoding.UTF8.GetString(bytes),@"\p{C}","").Trim();
    }
    static int Query(IntPtr api,string label,string filter,bool names,HashSet<ulong> all=null){
        int attempts=2;
#if BROWSER
        attempts=1;
#endif
        for(int attempt=0;attempt<attempts;attempt++){
            var snapshot=new HashSet<ulong>();
            int code=QueryOnce(api,label,filter,names,snapshot);
            if(code==0 && all!=null)all.UnionWith(snapshot);
            if(code!=14 || attempt+1==attempts)return code;
            Console.WriteLine("Unknown response 4. Waiting 65 seconds before one retry.");
            Thread.Sleep(65000);
        }
        return 14;
    }
    static int QueryOnce(IntPtr api,string label,string filter,bool names,HashSet<ulong> all){
        if(filter.Length==0 || filter.Length>=256) throw new ArgumentException("Invalid filter length");
        byte[] kv=new byte[512];
        Encoding.ASCII.GetBytes("gamedataor").CopyTo(kv,0);
        Encoding.ASCII.GetBytes(filter).CopyTo(kv,256);
        var ok=new HashSet<int>(); var failed=new HashSet<int>();
        var watch=Stopwatch.StartNew(); long first=-1; int result=-1;
        Notify[] callbacks={
            delegate(IntPtr s,IntPtr r,int i){ok.Add(i); if(first<0)first=watch.ElapsedMilliseconds;},
            delegate(IntPtr s,IntPtr r,int i){failed.Add(i);},
            delegate(IntPtr s,IntPtr r,int status){result=status;}
        };
        IntPtr obj=Marshal.AllocHGlobal(16), pair=Marshal.AllocHGlobal(512), req=IntPtr.Zero;
        try {
            Marshal.WriteIntPtr(obj,IntPtr.Add(obj,4));
            for(int i=0;i<3;i++) Marshal.WriteIntPtr(obj,4*(i+1),Marshal.GetFunctionPointerForDelegate(callbacks[i]));
            Marshal.Copy(kv,0,pair,512);
            IntPtr filters=pair;
            req=SteamAPI_ISteamMatchmakingServers_RequestInternetServerList(api,550,ref filters,1,obj);
            if(req==IntPtr.Zero) return 8;
#if BROWSER
            return LiveSession(api,req,ok,failed,ref result);
#else
            while(result<0 && watch.ElapsedMilliseconds<25000){
                SteamAPI_RunCallbacks();
                if(result<0) Thread.Sleep(25);
            }
            int total=SteamAPI_ISteamMatchmakingServers_GetServerCount(api,req);
            var servers=new Dictionary<ulong,string>();
            for(int i=0;i<total;i++){
                IntPtr row=SteamAPI_ISteamMatchmakingServers_GetServerDetails(api,req,i);
                if(row==IntPtr.Zero) continue;
                // gameserveritem_t begins with servernetadr_t m_NetAdr.
                uint ip=SteamAPI_servernetadr_t_GetIP(row);
                ushort port=SteamAPI_servernetadr_t_GetConnectionPort(row);
                if(ip==0 || port==0)continue;
                ulong key=((ulong)ip<<16)|port;
                if(all!=null) all.Add(key);
                if(ok.Contains(i)) servers[key]=names?ServerName(row):"";
            }
            Console.WriteLine("{0} status={1} listed={2} replied={3} failed={4} unique_live={5} first_ms={6} elapsed_ms={7}",
                label,result,total,ok.Count,failed.Count,servers.Count,first,watch.ElapsedMilliseconds);
            if(names){var rows=new List<string>(servers.Values);rows.Sort(StringComparer.Ordinal);foreach(string title in rows)Console.WriteLine("  "+title);}
            if(result==4)return 14;
            if(result!=0 && result!=2) return 9;
            if(label=="control") return total==0 && result==2?0:10;
            return total==0 || servers.Count>0?0:11;
#endif
        } finally {
            if(req!=IntPtr.Zero)SteamAPI_ISteamMatchmakingServers_ReleaseRequest(api,req);
            GC.KeepAlive(callbacks);
            Marshal.FreeHGlobal(obj); Marshal.FreeHGlobal(pair);
        }
    }
    static int CheckLists(List<uint> groups,bool names,bool verify){
        var api=SteamAPI_SteamMatchmakingServers_v002();
        if(api==IntPtr.Zero)return 12;
        if(verify){
            int control=Query(api,"control","grp:absent"+Guid.NewGuid().ToString("N")+"i",false);
            if(control!=0)return control;
            Thread.Sleep(32000);
        }
        var tags=groups.ConvertAll(id=>"grp:"+id+"i");
#if BROWSER
        if(!verify)OnGroups(groups);
#endif
        var combined=new HashSet<ulong>();
        int result=Query(api,"groups",String.Join(",",tags.ToArray()),names,combined);
        if(result!=0 || !verify)return result;
        var union=new HashSet<ulong>();
        for(int i=0;i<tags.Count;i++){
            Thread.Sleep(32000);
            int status=Query(api,"group-"+(i+1),tags[i],false,union);
            if(status!=0)return status;
        }
        var common=new HashSet<ulong>(combined);
        common.IntersectWith(union);
        Console.WriteLine("combined_unique={0} individual_union={1} shared={2} combined_only={3} individual_only={4}",
            combined.Count,union.Count,common.Count,combined.Count-common.Count,union.Count-common.Count);
        return 0;
    }
}
